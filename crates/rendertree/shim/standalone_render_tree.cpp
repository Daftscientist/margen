// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "standalone_render_tree.h"

#include "AXNotificationSink.h"
#include "ComposedTreeAncestorIterator.h"
#include "ComposedTreeIterator.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "ElementRendererFactory.h"
#include "HTMLBodyElement.h"
#include "HTMLSlotElement.h"
#include "LocalFrameViewLayoutContext.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "PseudoElement.h"
#include "PseudoElementUtilitiesInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBoxInlines.h"
#include "RenderCounter.h"
#include "RenderDescendantIterator.h"
#include "RenderDocumentExtension.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderInline.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "RenderTreeBuilder.h"
#include "RenderTreeBuilderGeneratedContent.h"
#include "RenderTreePosition.h"
#include "RenderTreeTeardown.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "StyleAdjuster.h"
#include "StyleChange.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleEnvironment.h"
#include "StyleResolveForDocument.h"
#include "StyleResolver.h"
#include "Text.h"
#include "RenderWidget.h"
#include "ResolvedStyle.h"
#include "StandaloneFrameView.h"
#include <wtf/HashMap.h>
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

namespace {

using Style::ComputedStyle;
using StyleChanges = OptionSet<Style::Change>;

// The new style of an element and how it differs from the style its renderer has. An element without a renderer counts as
// needing one (Change::Renderer).
struct ElementUpdate {
    std::unique_ptr<ComputedStyle> style;
    StyleChanges changes;
    // Whether a block in the flow was found among its children: ::first-line is given to the first one only.
    bool hasBlockChild { false };
};

// The nearest ancestor in the composed tree whose renderer holds the renderer of `node`: display: contents ancestors make
// none, and below any other ancestor without a renderer nothing is rendered.
RefPtr<Element> renderingAncestor(Node& node)
{
    for (auto& ancestor : composedTreeAncestors(node)) {
        if (ancestor.renderer())
            return &ancestor;
        if (!ancestor.hasDisplayContents())
            return nullptr;
    }
    return nullptr;
}

// One update of a tree: computes the style of every element of the document, then walks the document once and makes the
// renderers match. The rules for which node gets a renderer are the engine's (the style composer's RenderTreeUpdater), which
// works on the changes a style recalculation reports; this one compares the whole document.
class TreeUpdate {
public:
    TreeUpdate(Document& document, RenderView& view)
        : m_document(document)
        , m_view(view)
        , m_builder(view)
    {
    }

    // `inRenderTreeUpdate` is the document's flag, which only StandaloneRenderTree can reach. It is set once the styles are
    // known and only renderers change, as in RenderDocumentUpdateDriver::applyRenderTreeUpdate.
    void run(bool& inRenderTreeUpdate)
    {
        computeStyles();
        SetForScope updatingRenderers(inRenderTreeUpdate, true);
        updateViewStyle();
        replaceParentsThatMustBeRebuilt();
        updateRenderers();
        RenderTreeBuilderGeneratedContent::updateQuotes(m_view.get(), m_builder);
        updateCounters();
        m_builder.updateAfterDescendants(m_view);
    }

private:
    // An element on the path from the document to the node the walk is at.
    struct Parent {
        explicit Parent(ContainerNode& node)
            : element(dynamicDowncast<Element>(node))
        {
            if (auto* renderer = node.renderer())
                position.emplace(*renderer);
        }

        RefPtr<Element> element;
        const ElementUpdate* update { nullptr };
        // Where the renderers of its children go; none for display: contents, whose children go into an ancestor's renderer.
        std::optional<RenderTreePosition> position;
        SingleThreadWeakPtr<RenderObject> previousChildRenderer;
        bool hasPrecedingInFlowChild { false };
    };

    // MARK: Style

    void computeStyles()
    {
        // Resolving style does not change the tree, but the iterator would assert that nothing at all happened to it.
        auto descendants = composedTreeDescendants(m_document.get());
        auto it = descendants.begin();
        it.dropAssertions();
        for (auto end = descendants.end(); it != end;) {
            RefPtr element = dynamicDowncast<Element>(*it);
            if (!element) {
                it.traverseNext();
                continue;
            }
            auto update = computeStyle(*element);
            bool displayNone = !update.style || update.style->display() == Style::DisplayType::None;
            if (update.style)
                m_updates.add(*element, WTF::move(update));
            // Inside display: none nothing is rendered.
            if (displayNone)
                it.traverseNextSkippingChildren();
            else
                it.traverseNext();
        }
    }

    ElementUpdate computeStyle(Element& element)
    {
        auto& styleLayer = DOMLayerRegistry::style();
        auto* resolvedStyle = styleLayer.resolveComputedStyle(element, ResolveComputedStyleMode::Normal);
        if (!resolvedStyle)
            return { };

        auto* currentStyle = element.renderOrDisplayContentsStyle();
        auto changes = currentStyle ? Style::determineChanges(*currentStyle, *resolvedStyle) : StyleChanges { Style::Change::Renderer };
        if (element.hasInvalidRenderer())
            changes.add(Style::Change::Renderer);

        // The pseudo-elements that make renderers, and ::-webkit-scrollbar, which sizes the scrollbars of a scroll container.
        // Their styles hang off the element's.
        static constexpr PseudoElementType pseudoElementTypes[] = {
            PseudoElementType::FirstLetter, PseudoElementType::Marker, PseudoElementType::Before, PseudoElementType::After,
            PseudoElementType::Backdrop, PseudoElementType::WebKitScrollbar,
        };
        for (auto type : pseudoElementTypes) {
            Style::PseudoElementIdentifier identifier { type };
            const ComputedStyle* pseudoStyle = nullptr;
            if (rendersPseudoElement(element, *resolvedStyle, type)) {
                pseudoStyle = resolvedStyle->pseudoElementStyle(identifier);
                if (!pseudoStyle)
                    pseudoStyle = &styleLayer.resolvePseudoElementStyle(element, identifier);
            }
            auto* currentPseudoStyle = currentStyle ? currentStyle->pseudoElementStyle(identifier) : nullptr;
            if (pseudoStyle && currentPseudoStyle) {
                if (Style::determineChanges(*currentPseudoStyle, *pseudoStyle))
                    changes.add(Style::Change::NonInherited);
            } else if (pseudoStyle || currentPseudoStyle) {
                // A ::first-letter that comes or goes changes how the text is split into renderers.
                changes.add(type == PseudoElementType::FirstLetter ? Style::Change::Renderer : Style::Change::NonInherited);
            }
        }

        ElementUpdate update { makeUnique<ComputedStyle>(ComputedStyle::cloneIncludingPseudoElements(*resolvedStyle)), changes };
        updateFirstLineStyle(element, update, currentStyle);
        return update;
    }

    // MARK: ::first-line. The line of a block can be in a block inside it, and has inline boxes, which inherit from it (CSS
    // Pseudo-Elements 4, 2.1). Each of those boxes holds its style in that line, as with the composer
    // (TreeResolver::resolveAncestorFirstLinePseudoElement).

    void updateFirstLineStyle(Element& element, ElementUpdate& update, const ComputedStyle* currentStyle)
    {
        const Style::PseudoElementIdentifier firstLine { PseudoElementType::FirstLine };
        auto* currentFirstLineStyle = currentStyle ? currentStyle->pseudoElementStyle(firstLine) : nullptr;
        Ref resolver = element.styleResolver();
        if (!resolver->usesFirstLineRules() && !currentFirstLineStyle)
            return;

        ElementUpdate* parent = nullptr;
        for (auto& ancestor : composedTreeAncestors(element)) {
            auto it = m_updates.find(ancestor);
            if (it == m_updates.end())
                break;
            if (it->value.style->display() != Style::DisplayType::Contents) {
                parent = &it->value;
                break;
            }
        }

        // An element's own ::first-line is resolved by the rules that match it.
        if (!update.style->pseudoElementStyle(firstLine)) {
            std::optional<Style::ResolvedStyle> firstLineStyle;
            if (rendersPseudoElement(element, *update.style, PseudoElementType::FirstLine)) {
                auto& style = DOMLayerRegistry::style().resolvePseudoElementStyle(element, firstLine);
                update.style->addPseudoElementStyle(makeUnique<ComputedStyle>(ComputedStyle::clone(style)));
            } else if (update.style->display() == Style::DisplayType::InlineFlow) {
                if (auto* inherited = parent ? parent->style->pseudoElementStyle(firstLine) : nullptr)
                    firstLineStyle = resolver->styleForElement(element, { inherited, parent->style.get(), documentElementStyle() });
            } else if (RefPtr ancestor = parent && !parent->hasBlockChild ? ancestorWithFirstLine(element, *update.style) : nullptr) {
                firstLineStyle = protect(ancestor->styleResolver())->styleForPseudoElement(*ancestor, firstLine,
                    { update.style.get(), parent->style.get(), documentElementStyle() });
            }
            if (firstLineStyle) {
                firstLineStyle->style->setPseudoElementIdentifier({ firstLine });
                update.style->addPseudoElementStyle(WTF::move(firstLineStyle->style));
            }
        }
        if (parent && isBlockWithLinesOfItsParent(*update.style))
            parent->hasBlockChild = true;

        auto* newFirstLineStyle = update.style->pseudoElementStyle(firstLine);
        if (newFirstLineStyle && currentFirstLineStyle ? !!Style::determineChanges(*currentFirstLineStyle, *newFirstLineStyle) : newFirstLineStyle != currentFirstLineStyle)
            update.changes.add(Style::Change::NonInherited);
        if (!newFirstLineStyle)
            return;

        // ::before and ::after are inline boxes in it too.
        for (auto type : { PseudoElementType::Before, PseudoElementType::After }) {
            auto* pseudoStyle = update.style->pseudoElementStyle({ type });
            if (!pseudoStyle || pseudoStyle->display() != Style::DisplayType::InlineFlow)
                continue;
            if (auto style = resolver->styleForPseudoElement(element, { type }, { newFirstLineStyle, update.style.get(), documentElementStyle() })) {
                style->style->setPseudoElementIdentifier({ firstLine });
                const_cast<ComputedStyle&>(*pseudoStyle).addPseudoElementStyle(WTF::move(style->style));
            }
        }
    }

    const ComputedStyle* documentElementStyle() const
    {
        RefPtr documentElement = m_document->documentElement();
        auto* update = documentElement ? updateFor(*documentElement) : nullptr;
        return update ? update->style.get() : nullptr;
    }

    // Whether the first line of the parent can be the first line of this block.
    static bool isBlockWithLinesOfItsParent(const ComputedStyle& style)
    {
        return (style.display() == Style::DisplayType::BlockFlow || style.display() == Style::DisplayType::BlockFlowListItem)
            && !style.hasOutOfFlowPosition() && style.floating() == Float::None
            && style.overflowX() == Overflow::Visible && style.overflowY() == Overflow::Visible;
    }

    // The block whose ::first-line is in this one.
    RefPtr<Element> ancestorWithFirstLine(Element& element, const ComputedStyle& style) const
    {
        if (!isBlockWithLinesOfItsParent(style))
            return nullptr;
        for (auto& ancestor : composedTreeAncestors(element)) {
            auto* update = updateFor(ancestor);
            if (!update)
                return nullptr;
            if (update->style->display() == Style::DisplayType::Contents)
                continue;
            if (!Style::supportsFirstLineAndLetterPseudoElement(*update->style))
                return nullptr;
            if (update->style->hasPseudoStyle(PseudoElementType::FirstLine))
                return &ancestor;
            if (!isBlockWithLinesOfItsParent(*update->style))
                return nullptr;
        }
        return nullptr;
    }

    static bool rendersPseudoElement(const Element& element, const ComputedStyle& style, PseudoElementType type)
    {
        if (!style.hasPseudoStyle(type) || style.display() == Style::DisplayType::None)
            return false;
        switch (type) {
        case PseudoElementType::FirstLine:
        case PseudoElementType::FirstLetter:
            return Style::supportsFirstLineAndLetterPseudoElement(style);
        case PseudoElementType::Marker:
            return style.display() == Style::DisplayType::BlockFlowListItem;
        case PseudoElementType::Backdrop:
            return element.isInTopLayer();
        case PseudoElementType::WebKitScrollbar:
            return style.overflowX() == Overflow::Scroll || style.overflowY() == Overflow::Scroll;
        default:
            return true;
        }
    }

    const ElementUpdate* updateFor(const Element& element) const
    {
        auto it = m_updates.find(const_cast<Element&>(element));
        return it == m_updates.end() ? nullptr : &it->value;
    }

    // The view (the initial containing block) has the document's style, with the writing mode and direction of the root
    // element or of <body> (CSS Writing Modes 4, 8.1).
    void updateViewStyle()
    {
        auto viewStyle = Style::resolveDocumentStyle(m_document.get());
        RefPtr documentElement = m_document->documentElement();
        auto* rootUpdate = documentElement ? updateFor(*documentElement) : nullptr;
        if (rootUpdate) {
            RefPtr body = m_document->body();
            auto* bodyUpdate = body ? updateFor(*body) : nullptr;
            auto propagated = Style::Adjuster::computeRootPropagation({
                *rootUpdate->style,
                bodyUpdate ? bodyUpdate->style.get() : nullptr,
                viewStyle.writingMode(),
                viewStyle,
                PaginationMode::Unpaginated,
            });
            if (propagated.initialContainingBlockUpdate)
                viewStyle = WTF::move(*propagated.initialContainingBlockUpdate);
            if (propagated.documentElement) {
                auto& update = m_updates.find(*documentElement)->value;
                update.style->setWritingMode(propagated.documentElement->writingMode);
                update.style->setDirection(propagated.documentElement->direction);
                update.changes.add(Style::Change::Inherited);
            }
        }
        if (Style::determineChanges(m_view->style(), viewStyle))
            setRendererStyle(m_view.get(), WTF::move(viewStyle));
    }

    // Some parents arrange their children's renderers in ways the builder cannot change one child at a time (columns, blocks
    // inside inlines, anonymous flex items). When such a child gets or loses its renderer, the parent is rebuilt with it.
    void replaceParentsThatMustBeRebuilt()
    {
        Vector<Ref<Element>> changed;
        for (auto& [element, update] : m_updates) {
            bool hasOrGetsRenderer = element->renderer() || element->hasDisplayContents() || update.style->display() != Style::DisplayType::None;
            if (update.changes.contains(Style::Change::Renderer) && hasOrGetsRenderer)
                changed.append(element);
        }
        while (!changed.isEmpty()) {
            Ref element = changed.takeLast();
            RefPtr parent = renderingAncestor(element);
            if (!parent || !mustBeRebuiltWithChild(*parent->renderer(), element))
                continue;
            auto it = m_updates.find(*parent);
            if (it == m_updates.end() || it->value.changes.contains(Style::Change::Renderer))
                continue;
            it->value.changes.add(Style::Change::Renderer);
            changed.append(parent.releaseNonNull());
        }
    }

    static bool mustBeRebuiltWithChild(const RenderElement& parentRenderer, const Element& child)
    {
        if (is<RenderFlexibleBox>(parentRenderer)) {
            RefPtr previous = child.previousSibling();
            RefPtr next = child.nextSibling();
            if (previous && previous->renderer() && next && next->renderer()) {
                auto* previousParent = previous->renderer()->parent();
                if (previousParent && previousParent->isAnonymousBlock())
                    return true;
            }
        }
        if (is<RenderInline>(parentRenderer)) {
            auto* renderer = child.renderer();
            if (renderer && renderer->isInFlow() && !renderer->isInline())
                return true;
        }
        return RenderTreeBuilder::isRebuildRootForChildren(parentRenderer);
    }

    // MARK: Renderers

    void updateRenderers()
    {
        m_parents.append(Parent { m_document.get() });

        auto descendants = composedTreeDescendants(m_document.get());
        auto it = descendants.begin();
        // Creating renderers can touch the shadow trees of form controls, which the iterator would assert against.
        it.dropAssertions();
        for (auto end = descendants.end(); it != end;) {
            popParentsToDepth(it.depth());

            Ref node = *it;
            if (auto* renderer = node->renderer())
                position().invalidateNextSibling(*renderer);
            else if (auto* element = dynamicDowncast<Element>(node.get()); element && element->hasDisplayContents())
                position().invalidateNextSibling();

            if (RefPtr text = dynamicDowncast<Text>(node.get())) {
                updateText(*text);
                rememberPreviousRenderer(*text);
                it.traverseNextSkippingChildren();
                continue;
            }

            Ref element = downcast<Element>(node.get());
            auto* update = updateFor(element);
            if (update)
                updateElement(element, *update);
            element->setHasValidStyle();
            rememberPreviousRenderer(element);

            bool canHaveRenderedDescendants = element->renderer() || (element->hasDisplayContents() && allowsRenderer(position().parent(), element));
            if (!update || !canHaveRenderedDescendants) {
                it.traverseNextSkippingChildren();
                continue;
            }

            Parent parent { element };
            parent.update = update;
            m_parents.append(WTF::move(parent));
            updateBeforeOrAfter(element, *update, PseudoElementType::Before);
            it.traverseNext();
        }

        popParentsToDepth(0);
    }

    void popParentsToDepth(unsigned depth)
    {
        while (m_parents.size() > depth) {
            // The walk is done with the descendants of this parent.
            if (RefPtr element = m_parents.last().element) {
                updateBeforeOrAfter(*element, *m_parents.last().update, PseudoElementType::After);
                if (auto* renderer = element->renderer()) {
                    updateBackdrop(*renderer);
                    m_builder.updateAfterDescendants(*renderer);
                    if (element->hasCustomStyleResolveCallbacks() && m_created.contains(*element))
                        element->didAttachRenderers();
                }
            }
            bool isDisplayContents = !m_parents.last().position;
            m_parents.removeLast();
            if (isDisplayContents && !m_parents.isEmpty())
                position().invalidateNextSibling();
        }
    }

    // The nearest parent with a renderer, which the renderers made at this point of the walk go into.
    Parent& renderingParent()
    {
        for (auto& parent : m_parents | std::views::reverse) {
            if (parent.position)
                return parent;
        }
        RELEASE_ASSERT_NOT_REACHED(); // The document's own parent entry has the view.
    }

    RenderTreePosition& position() { return *renderingParent().position; }

    void rememberPreviousRenderer(Node& node)
    {
        auto* renderer = node.renderer();
        if (!renderer)
            return;
        auto& parent = renderingParent();
        parent.previousChildRenderer = *renderer;
        if (renderer->isInFlow())
            parent.hasPrecedingInFlowChild = true;
    }

    static bool allowsRenderer(const RenderElement& parentRenderer, const Node& child)
    {
        if (!parentRenderer.canHaveChildren() && !(child.isPseudoElement() && parentRenderer.canHaveGeneratedChildren()))
            return false;
        RefPtr parentElement = parentRenderer.element();
        return !parentElement || parentElement->childShouldCreateRenderer(child);
    }

    void setRendererStyle(RenderElement& renderer, ComputedStyle&& style)
    {
        auto oldStyle = ComputedStyle::clone(renderer.style());
        renderer.setStyle(WTF::move(style), Style::DifferenceResult::Equal);
        m_builder.normalizeTreeAfterStyleChange(renderer, oldStyle);
    }

    void updateElement(Element& element, const ElementUpdate& update)
    {
        auto style = ComputedStyle::cloneIncludingPseudoElements(*update.style);

        // An accessibility tree of the document, if there is one, follows the render tree.
        if (CheckedPtr sink = m_document->axSink())
            sink->onStyleChange(element, update.changes, element.renderOrDisplayContentsStyle(), &style);

        if (update.changes.contains(Style::Change::Renderer) && (element.renderer() || element.hasDisplayContents())) {
            // The position may be before a renderer that is about to go.
            if (!element.renderer())
                position().invalidateNextSibling();
            RenderTreeTeardown::tearDownRenderers(element, RenderTreeTeardown::TeardownType::RendererUpdate, m_builder);
        }

        bool hasDisplayContents = style.display() == Style::DisplayType::Contents;
        bool hasDisplayNone = style.display() == Style::DisplayType::None && !element.rendererIsNeeded(style);
        if (hasDisplayContents || hasDisplayNone) {
            element.storeDisplayContentsOrNoneStyle(makeUnique<ComputedStyle>(WTF::move(style)));
            return;
        }
        element.clearDisplayContentsOrNoneStyle();

        if (auto* renderer = element.renderer()) {
            if (update.changes)
                setRendererStyle(*renderer, WTF::move(style));
            return;
        }
        createRendererFor(element, WTF::move(style));
    }

    void createRendererFor(Element& element, ComputedStyle&& style)
    {
        if (!allowsRenderer(position().parent(), element) || !element.rendererIsNeeded(style))
            return;

        if (element.hasCustomStyleResolveCallbacks())
            element.willAttachRenderers();

        position().computeNextSibling(element);
        auto insertionPosition = position();
        auto renderer = createRendererForElement(element, WTF::move(style), insertionPosition);
        if (!renderer || !insertionPosition.parent().isChildAllowed(*renderer, renderer->style()))
            return;

        element.setRenderer(renderer.get());
        renderer->initializeStyle();
        m_builder.attach(insertionPosition.parent(), WTF::move(renderer), insertionPosition.nextSibling());
        m_created.add(element);
        if (CheckedPtr sink = m_document->axSink())
            sink->onRendererCreated(element);
    }

    // MARK: Text

    void updateText(Text& text)
    {
        bool isNeeded = needsTextRenderer(text);
        auto wrapperStyle = displayContentsWrapperStyle();

        if (auto* renderer = text.renderer()) {
            auto* wrapper = renderer->inlineWrapperForDisplayContents();
            if (isNeeded && !!wrapper == !!wrapperStyle) {
                if (wrapper && Style::determineChanges(wrapper->style(), *wrapperStyle))
                    wrapper->setStyle(WTF::move(*wrapperStyle));
                if (renderer->originalText() != text.data())
                    renderer->setText(text.data());
                text.setHasValidStyle();
                return;
            }
            RenderTreeTeardown::tearDownTextRenderer(text, nullptr, m_builder);
        }
        text.setHasValidStyle();
        if (isNeeded)
            createTextRenderer(text, WTF::move(wrapperStyle));
    }

    void createTextRenderer(Text& text, std::unique_ptr<ComputedStyle>&& wrapperStyle)
    {
        auto renderer = text.createTextRenderer(position().parent().style());
        position().computeNextSibling(text);
        auto& parent = position().parent();
        if (!parent.isChildAllowed(*renderer, parent.style()))
            return;

        text.setRenderer(renderer.get());
        attachTextRenderer(WTF::move(renderer), parent, WTF::move(wrapperStyle));
        if (CheckedPtr sink = m_document->axSink())
            sink->onRendererCreated(text);
    }

    void attachTextRenderer(RenderPtr<RenderText>&& renderer, RenderElement& parent, std::unique_ptr<ComputedStyle>&& wrapperStyle)
    {
        if (!wrapperStyle) {
            m_builder.attach(parent, WTF::move(renderer), position().nextSibling());
            return;
        }

        // The text of a display: contents element whose inherited style differs from the parent box's: an anonymous inline
        // carries the style.
        auto wrapper = createRenderer<RenderInline>(RenderObject::Type::Inline, m_document.get(), WTF::move(*wrapperStyle));
        wrapper->initializeStyle();
        auto& attachedWrapper = *wrapper;
        m_builder.attach(parent, WTF::move(wrapper), position().nextSibling());
        renderer->setInlineWrapperForDisplayContents(&attachedWrapper);
        m_builder.attach(attachedWrapper, WTF::move(renderer));
    }

    std::unique_ptr<ComputedStyle> displayContentsWrapperStyle()
    {
        auto& parent = m_parents.last();
        if (parent.position || !parent.update)
            return nullptr;
        if (position().parent().style().inheritedEqual(*parent.update->style))
            return nullptr;
        auto style = ComputedStyle::createPtr();
        style->inheritFrom(*parent.update->style);
        return style;
    }

    // Whether a text node is rendered. Text always is, but white space alone often is not: between blocks, table parts and
    // flex or grid items, or where a line would start with it.
    bool needsTextRenderer(const Text& text)
    {
        auto& parent = renderingParent();
        return RenderTreeWhiteSpace::textRendererIsNeeded(parent.position->parent(), text, parent.previousChildRenderer.get(), parent.hasPrecedingInFlowChild);
    }

    // MARK: Generated content

    void updateBeforeOrAfter(Element& element, const ElementUpdate& update, PseudoElementType type)
    {
        if (is<PseudoElement>(element))
            return;
        bool isBefore = type == PseudoElementType::Before;
        RefPtr pseudoElement = isBefore ? element.beforePseudoElement() : element.afterPseudoElement();
        if (auto* renderer = pseudoElement ? pseudoElement->renderer() : nullptr)
            position().invalidateNextSibling(*renderer);

        auto* style = update.style->pseudoElementStyle({ type });
        if (!style || !position().parent().canHaveGeneratedChildren() || !Style::pseudoElementRendererIsNeeded(*style)) {
            if (isBefore)
                RenderTreeTeardown::removeBeforePseudoElement(element, m_builder);
            else
                RenderTreeTeardown::removeAfterPseudoElement(element, m_builder);
            return;
        }

        auto* currentStyle = pseudoElement ? pseudoElement->renderOrDisplayContentsStyle() : nullptr;
        auto changes = currentStyle ? Style::determineChanges(*style, *currentStyle) : StyleChanges { Style::Change::Renderer };
        if (changes) {
            pseudoElement = element.ensurePseudoElement(type);
            bool hasDisplayContents = style->display() == Style::DisplayType::Contents;
            ElementUpdate pseudoUpdate { nullptr, changes };
            if (hasDisplayContents) {
                // The content still needs a box to be in: an inline one that inherits from the display: contents style.
                pseudoUpdate.style = ComputedStyle::createPtr();
                pseudoUpdate.style->setPseudoElementIdentifier({ { type } });
                pseudoUpdate.style->inheritFrom(*style);
                pseudoUpdate.style->copyContentFrom(*style);
                pseudoUpdate.style->copyPseudoElementsFrom(*style);
            } else
                pseudoUpdate.style = makeUnique<ComputedStyle>(ComputedStyle::cloneIncludingPseudoElements(*style));
            updateElement(*pseudoElement, pseudoUpdate);
            if (hasDisplayContents)
                pseudoElement->storeDisplayContentsOrNoneStyle(makeUnique<ComputedStyle>(ComputedStyle::cloneIncludingPseudoElements(*style)));

            if (auto* renderer = pseudoElement->renderer()) {
                if (changes.contains(Style::Change::Renderer))
                    RenderTreeBuilderGeneratedContent::createContentRenderers(m_builder, *renderer, *style, type);
                else
                    RenderTreeBuilderGeneratedContent::updateStyleForContentRenderers(*renderer, *style);
                m_builder.updateAfterDescendants(*renderer);
            }
        }
        if (pseudoElement && isBefore)
            rememberPreviousRenderer(*pseudoElement);
    }

    void updateBackdrop(RenderElement& renderer)
    {
        auto existing = renderer.pseudoElementRenderer(PseudoElementType::Backdrop);
        auto* style = renderer.element()->isInTopLayer() ? renderer.style().pseudoElementStyle({ PseudoElementType::Backdrop }) : nullptr;
        if (!style || style->display() == Style::DisplayType::None) {
            if (existing)
                m_builder.destroy(*existing);
            return;
        }
        auto newStyle = ComputedStyle::clone(*style);
        if (existing) {
            existing->setStyle(WTF::move(newStyle));
            return;
        }
        auto backdrop = createRenderer<RenderBlockFlow>(RenderObject::Type::BlockFlow, m_document.get(), WTF::move(newStyle));
        backdrop->initializeStyle();
        renderer.setPseudoElementRenderer(PseudoElementType::Backdrop, *backdrop);
        m_builder.attach(m_view.get(), WTF::move(backdrop));
    }

    // `content: open-quote` and the like: the depth of a quote depends on the quotes before it, inside the same style
    // containment (CSS Containment 2, 3.3).
    void updateCounters()
    {
        // The value of a counter can depend on one updated after it, so go over them twice, as the engine does.
        for (unsigned pass = 0; pass < 2; ++pass) {
            for (auto& counter : m_view->takeCountersNeedingUpdate())
                counter.updateCounter();
        }
    }

    const Ref<Document> m_document;
    const CheckedRef<RenderView> m_view;
    RenderTreeBuilder m_builder;
    HashMap<Ref<Element>, ElementUpdate> m_updates;
    HashSet<Ref<Element>> m_created;
    Vector<Parent> m_parents;
};

} // namespace

WTF_MAKE_TZONE_ALLOCATED_IMPL(StandaloneRenderTree);

auto StandaloneRenderTree::statusFor(const Document& document) -> Status
{
    if (renderViewOf(document) || document.frameView())
        return Status::HasRenderTree;
    if (!document.styleEnvironment())
        return Status::NoViewport;
    return Status::Ok;
}

std::unique_ptr<StandaloneRenderTree> StandaloneRenderTree::build(Document& document, Status& status)
{
    status = statusFor(document);
    if (status != Status::Ok)
        return nullptr;
    std::unique_ptr<StandaloneRenderTree> tree { new StandaloneRenderTree(document) };
    tree->update();
    return tree;
}

StandaloneRenderTree::StandaloneRenderTree(Document& document)
    : m_document(document)
    , m_frameView(StandaloneFrameView::create(document))
{
    document.setHostlessFrameView(m_frameView.ptr());
    auto& renderState = RenderDocumentExtension::ensure(document);
    renderState.renderView = createRenderer<RenderView>(document, Style::ComputedStyle::create());
    m_view = renderState.renderView.get();
    document.Node::setRenderer(m_view);
    m_view->initializeStyle();
    if (CheckedPtr sink = document.axSink())
        sink->onRendererCreated(document);
}

StandaloneRenderTree::~StandaloneRenderTree()
{
    auto& document = m_document.get();
    {
        WidgetHierarchyUpdatesSuspensionScope suspendWidgetHierarchyUpdates;
        SetForScope beingDestroyed(document.m_renderTreeBeingDestroyed, true);

        if (RefPtr documentElement = document.documentElement())
            RenderTreeTeardown::tearDownRenderers(*documentElement);

        // The builder must be gone before the view is.
        {
            RenderTreeBuilder builder(*m_view);
            while (auto* child = m_view->firstChild())
                builder.destroy(*child);
            m_frameView->layoutContext().deleteDetachedRenderersNow();
            m_frameView->layoutContext().deleteDetachedInlineContentNow();
        }

        // A renderer frees itself; the owner lets go of it.
        auto& renderState = RenderDocumentExtension::ensure(document);
        m_view->destroy();
        renderState.renderView.release();
        document.Node::setRenderer(nullptr);
    }
    document.setHostlessFrameView(nullptr);
}

void StandaloneRenderTree::update()
{
    // Form controls and SVG <use> build the shadow trees that hold their parts when the tree is next brought up to date.
    for (auto& element : copyToVectorOf<Ref<Element>>(m_document->m_elementsWithPendingUserAgentShadowTreeUpdates))
        element->updateUserAgentShadowTree();

    m_frameView->updateViewportSize();
    TreeUpdate { m_document.get(), *m_view }.run(m_document->m_inRenderTreeUpdate);
    // Whoever built the tree lays it out when it wants to (boxlayout), not a timer.
    m_frameView->layoutContext().unscheduleLayout();
}

} // namespace WebCore
