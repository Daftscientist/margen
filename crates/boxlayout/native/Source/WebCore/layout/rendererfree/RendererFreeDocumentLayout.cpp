// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RendererFreeDocumentLayout.h"

#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FontCascade.h"
#include "FontCascadeInlines.h"
#include "FormattingContext.h"
#include "HTMLElement.h"
#include "HTMLNames.h"
#include "InlineDisplayContent.h"
#include "InlineFormattingContext.h"
#include "InlineFormattingContextAdapter.h"
#include "LayoutBoxGeometry.h"
#include "LayoutChildIterator.h"
#include "LayoutContext.h"
#include "LayoutElementBox.h"
#include "LayoutInitialContainingBlock.h"
#include "LayoutInlineTextBox.h"
#include "LayoutIntegrationFormattingContextLayout.h"
#include "LayoutPhase.h"
#include "LayoutState.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleEnvironment.h"
#include "StyleStandaloneViewport.h"
#include "Text.h"
#include "TextRun.h"
#include "TextUtil.h"
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>

namespace WebCore {
namespace Layout {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RendererFreeDocumentLayout);

namespace {

using Children = Vector<std::unique_ptr<Box>>;

// Inline-level content of a block container: text and inline-level element boxes.
bool isInlineContent(const Box& box)
{
    return is<InlineTextBox>(box) || box.isInlineLevelBox();
}

// Builds the layout box tree of a document from its DOM and computed styles, following the render tree's rules for the
// boxes it supports (RenderTreeUpdater for which nodes make boxes, RenderTreeBuilder for anonymous blocks).
class BoxTreeBuilder {
public:
    BoxTreeBuilder(Document& document, HashMap<const Node*, CheckedPtr<const Box>>& boxForNode, Vector<Ref<Node>>& nodes)
        : m_document(document)
        , m_boxForNode(boxForNode)
        , m_nodes(nodes)
    {
    }

    std::unique_ptr<InitialContainingBlock> build()
    {
        // LayoutContext::layout gives the initial containing block the viewport size.
        auto initialContainingBlock = makeUnique<InitialContainingBlock>(initialContainingBlockStyle());

        if (RefPtr documentElement = m_document->documentElement()) {
            Children children;
            appendElement(*documentElement, *initialContainingBlock, false, children);
            attachChildren(*initialContainingBlock, WTF::move(children));
        }
        return initialContainingBlock;
    }

    const String& unsupported() const { return m_unsupported; }

private:
    // The style of the initial containing block. The engine gives it the document's style (Style::resolveDocumentStyle,
    // the style of the render view), which reads the page's zoom, frame scale and pagination from the document's host; a
    // document without a host has none of those, so its initial containing block has the initial values (horizontal
    // writing mode, left to right, no zoom), as Style::resolveDocumentStyle would give it with a host that sets none.
    // Layout reads the writing mode and direction of the initial containing block; its own font is never used, as it
    // holds no text.
    static Style::ComputedStyle initialContainingBlockStyle()
    {
        auto style = Style::ComputedStyle::create();
        style.setDisplay(Style::DisplayType::BlockFlow);
        return style;
    }

    void setBox(Node& node, const Box& box)
    {
        if (!m_unsupported.isNull())
            return;
        m_boxForNode.set(&node, &box);
        m_nodes.append(node);
    }

    void fail(const Element& element, ASCIILiteral reason)
    {
        if (!m_unsupported.isNull())
            return;
        m_unsupported = makeString('<', element.localName(), ">: "_s, reason);
        // The boxes built so far are dropped as the building unwinds; nothing may point at them.
        m_boxForNode.clear();
        m_nodes.clear();
    }

    static Box::ElementAttributes elementAttributes(const Element& element)
    {
        if (element.document().documentElement() == &element)
            return { Box::NodeType::DocumentElement, Box::IsAnonymous::No };
        if (element.hasTagName(HTMLNames::bodyTag))
            return { Box::NodeType::Body, Box::IsAnonymous::No };
        if (element.hasTagName(HTMLNames::brTag))
            return { Box::NodeType::LineBreak, Box::IsAnonymous::No };
        if (element.hasTagName(HTMLNames::wbrTag))
            return { Box::NodeType::WordBreakOpportunity, Box::IsAnonymous::No };
        return { Box::NodeType::GenericElement, Box::IsAnonymous::No };
    }

    // Elements whose renderer is not a plain block or inline container (replaced content, form controls, and elements
    // whose rendering comes from a user agent shadow tree or a special renderer).
    static bool needsSpecialRenderer(const Element& element)
    {
        if (!element.isHTMLElement())
            return true; // SVG and MathML.
        static constexpr std::array tags {
            &HTMLNames::imgTag, &HTMLNames::videoTag, &HTMLNames::audioTag, &HTMLNames::canvasTag, &HTMLNames::iframeTag,
            &HTMLNames::frameTag, &HTMLNames::framesetTag, &HTMLNames::embedTag, &HTMLNames::objectTag, &HTMLNames::inputTag,
            &HTMLNames::textareaTag, &HTMLNames::selectTag, &HTMLNames::buttonTag, &HTMLNames::meterTag, &HTMLNames::progressTag,
            &HTMLNames::fieldsetTag, &HTMLNames::legendTag, &HTMLNames::detailsTag, &HTMLNames::summaryTag, &HTMLNames::marqueeTag,
            &HTMLNames::attachmentTag, &HTMLNames::modelTag,
        };
        for (auto* tag : tags) {
            if (element.hasTagName(tag->get()))
                return true;
        }
        return false;
    }

    // The boxes the children of `parent` make, appended to `children`. An element with display: contents makes no box;
    // its children take its place.
    void appendChildren(const ContainerNode& parent, const ElementBox& parentBox, bool parentIsInlineBox, Children& children)
    {
        for (RefPtr child = parent.firstChild(); child && m_unsupported.isNull(); child = child->nextSibling()) {
            if (RefPtr element = dynamicDowncast<Element>(*child))
                appendElement(*element, parentBox, parentIsInlineBox, children);
            else if (RefPtr text = dynamicDowncast<Text>(*child))
                appendText(*text, parentBox, parentIsInlineBox, children);
        }
    }

    // RenderTreeUpdater::textRendererIsNeeded: white space between blocks, before any inline content of a block, or after
    // a line break, makes no box.
    static bool textBoxIsNeeded(const Text& text, const Style::ComputedStyle& parentStyle, bool parentIsInlineBox, const Children& precedingSiblings)
    {
        if (!text.length())
            return false;
        if (!text.containsOnlyASCIIWhitespace())
            return true;
        auto* previous = precedingSiblings.isEmpty() ? nullptr : precedingSiblings.last().get();
        if (is<InlineTextBox>(previous))
            return true;
        if (parentStyle.preserveNewline())
            return true;
        if (previous && previous->isLineBreakBox())
            return false;
        if (parentIsInlineBox)
            return !previous || isInlineContent(*previous) || previous->isOutOfFlowPositioned();
        for (auto& sibling : precedingSiblings | std::views::reverse) {
            if (sibling->isInFlow())
                return isInlineContent(*sibling);
        }
        return false;
    }

    void appendText(Text& text, const ElementBox& parentBox, bool parentIsInlineBox, Children& children)
    {
        // A text node takes the style of its parent element (the element itself when it has display: contents).
        RefPtr parentElement = text.parentElement();
        auto* parentStyle = parentElement ? resolvedStyle(*parentElement) : &parentBox.style();
        if (!parentStyle || !textBoxIsNeeded(text, *parentStyle, parentIsInlineBox, children))
            return;

        // FIXME: text-transform and -webkit-text-security are applied by the render tree (RenderText::text()); without
        // it the text is laid out as it is in the DOM.
        auto content = text.data();
        auto& fontCascade = parentStyle->fontCascade();
        auto characteristics = EnumSet<InlineTextBox::ContentCharacteristic> { };
        auto fontCodePath = (content.containsOnlyASCII() || content.is8Bit()) ? FontCascade::CodePath::Simple : FontCascade::characterRangeCodePath(content.span16());
        if (fontCodePath == FontCascade::CodePath::Simple)
            characteristics.add(InlineTextBox::ContentCharacteristic::CanUseSimpleFontCodepath);
        if (canUseSimplifiedTextMeasuring(content, fontCascade, parentStyle->collapseWhiteSpace()))
            characteristics.add(InlineTextBox::ContentCharacteristic::CanUseSimplifiedContentMeasuring);
        if (TextUtil::hasPositionDependentContentWidth(content))
            characteristics.add(InlineTextBox::ContentCharacteristic::HasPositionDependentContentWidth);
        if (TextUtil::containsStrongDirectionalityText(content))
            characteristics.add(InlineTextBox::ContentCharacteristic::HasStrongDirectionalityContent);

        // As Layout::TreeBuilder: inside an inline box the text has the box's style, elsewhere an anonymous inline style.
        auto style = parentIsInlineBox && parentStyle == &parentBox.style()
            ? Style::ComputedStyle::clone(*parentStyle)
            : Style::ComputedStyle::createAnonymousStyleWithDisplay(*parentStyle, Style::DisplayType::InlineFlow);
        auto box = makeUnique<InlineTextBox>(content, false, characteristics, WTF::move(style));
        setBox(text, *box);
        children.append(WTF::move(box));
    }

    template<typename CharacterType>
    static bool canUseSimplifiedTextMeasuringForCharacters(std::span<const CharacterType> characters, const FontCascade& fontCascade, bool whitespaceIsCollapsed)
    {
        Ref primaryFont = fontCascade.primaryFont();
        for (auto character : characters) {
            if (!fontCascade.canUseSimplifiedTextMeasuring(character, FontVariant::Auto, whitespaceIsCollapsed, primaryFont))
                return false;
        }
        return true;
    }

    // The same test as Layout::TreeBuilder's.
    static bool canUseSimplifiedTextMeasuring(StringView content, const FontCascade& fontCascade, bool whitespaceIsCollapsed)
    {
        if (fontCascade.codePath(TextRun(content)) == FontCascade::CodePath::Complex)
            return false;
        if (fontCascade.wordSpacing() || fontCascade.letterSpacing())
            return false;
        if (content.is8Bit())
            return canUseSimplifiedTextMeasuringForCharacters(content.span8(), fontCascade, whitespaceIsCollapsed);
        return canUseSimplifiedTextMeasuringForCharacters(content.span16(), fontCascade, whitespaceIsCollapsed);
    }

    static const Style::ComputedStyle* resolvedStyle(Element& element)
    {
        return DOMLayerRegistry::style().resolveComputedStyle(element, ResolveComputedStyleMode::Normal);
    }

    void appendElement(Element& element, const ElementBox& parentBox, bool parentIsInlineBox, Children& children)
    {
        auto* style = resolvedStyle(element);
        if (!style)
            return;
        auto display = style->display();
        if (display == Style::DisplayType::None)
            return;
        if (display == Style::DisplayType::Contents) {
            appendChildren(element, parentBox, parentIsInlineBox, children);
            return;
        }
        if (element.shadowRoot())
            return fail(element, "elements with a shadow tree are not laid out without the render tree yet"_s);
        if (needsSpecialRenderer(element))
            return fail(element, "replaced elements, form controls and elements with a special renderer are not laid out without the render tree yet"_s);
        // A sticky box is offset against the scrollport of its nearest scrolling ancestor, which the layout core does not
        // know about (the render tree's layers do). Fixed boxes need no scrolling: nothing here is ever scrolled, so the
        // viewport is the initial containing block, as the layout core takes it.
        if (style->position() == PositionType::Sticky)
            return fail(element, "sticky positioning is not laid out without the render tree yet"_s);

        auto attributes = elementAttributes(element);
        auto clonedStyle = Style::ComputedStyle::clone(*style);
        if (attributes.nodeType == Box::NodeType::LineBreak || attributes.nodeType == Box::NodeType::WordBreakOpportunity) {
            // As Layout::TreeBuilder does for RenderLineBreak.
            clonedStyle.setDisplay(Style::DisplayType::InlineFlow);
            clonedStyle.setFloating(Float::None);
            clonedStyle.setPosition(PositionType::Static);
            auto box = makeUnique<ElementBox>(WTF::move(attributes), WTF::move(clonedStyle));
            setBox(element, *box);
            children.append(WTF::move(box));
            return;
        }

        auto isSupportedDisplay = display == Style::DisplayType::BlockFlow
            || display == Style::DisplayType::BlockFlowRoot
            || display == Style::DisplayType::BlockFlowListItem
            || display == Style::DisplayType::InlineFlow
            || display == Style::DisplayType::InlineFlowRoot;
        if (!isSupportedDisplay)
            return fail(element, "tables, flex, grid and ruby are not laid out without the render tree yet"_s);

        auto box = makeUnique<ElementBox>(WTF::move(attributes), WTF::move(clonedStyle));
        auto isInlineBox = box->isInlineBox() && box->isInFlow();
        if (parentIsInlineBox && box->isBlockLevelBox() && box->isInFlow())
            return fail(element, "a block inside an inline box (a continuation in the render tree) is not laid out without the render tree yet"_s);

        Children grandchildren;
        appendChildren(element, *box, isInlineBox, grandchildren);
        if (!m_unsupported.isNull())
            return;
        attachChildren(*box, WTF::move(grandchildren));
        setBox(element, *box);
        children.append(WTF::move(box));
    }

    // RenderBlock::makeChildrenNonInline: when a block container has both block-level and inline-level children, every run
    // of inline content (with the floats and out-of-flow boxes among it) is wrapped in an anonymous block box. A run of
    // floats and out-of-flow boxes alone is not.
    void attachChildren(ElementBox& container, Children&& children)
    {
        auto hasInFlowBlockLevelChild = std::ranges::any_of(children, [](auto& child) { return child->isInFlow() && !isInlineContent(*child); });
        auto hasInlineContent = std::ranges::any_of(children, [](auto& child) { return isInlineContent(*child); });
        if (!hasInFlowBlockLevelChild || !hasInlineContent || container.isInlineBox()) {
            for (auto& child : children)
                container.appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(child)));
            return;
        }

        auto isRunContent = [](const Box& box) { return isInlineContent(box) || box.isFloatingOrOutOfFlowPositioned(); };
        size_t index = 0;
        while (index < children.size()) {
            if (!isRunContent(*children[index])) {
                container.appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(children[index++])));
                continue;
            }
            auto runEnd = index;
            auto runHasInlineContent = false;
            while (runEnd < children.size() && isRunContent(*children[runEnd]))
                runHasInlineContent |= isInlineContent(*children[runEnd++]);
            if (!runHasInlineContent) {
                while (index < runEnd)
                    container.appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(children[index++])));
                continue;
            }
            auto anonymousBlock = makeUniqueRef<ElementBox>(Box::ElementAttributes { Box::NodeType::GenericElement, Box::IsAnonymous::Yes }, Style::ComputedStyle::createAnonymousStyleWithDisplay(container.style(), Style::DisplayType::BlockFlow));
            while (index < runEnd)
                anonymousBlock->appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(children[index++])));
            container.appendChild(WTF::move(anonymousBlock));
        }
    }

    Ref<Document> m_document;
    HashMap<const Node*, CheckedPtr<const Box>>& m_boxForNode;
    Vector<Ref<Node>>& m_nodes;
    String m_unsupported;
};

// The layout core asks its integration to lay out the boxes that the line builder places as a whole (floats and atomic
// inline-level boxes) and for intrinsic sizes. Without a render tree, the layout core answers itself.
void layoutWithFormattingContextForBox(const ElementBox& box, std::optional<LayoutUnit>, std::optional<LayoutUnit>, LayoutState& layoutState)
{
    // The width and height constraints are given only by grid and ruby layout, which this driver does not build.
    InlineFormattingContextAdapter::layoutBoxWithOwnFormattingContext(box, layoutState);
}

LayoutUnit horizontalMarginBorderAndPadding(const ElementBox& box, const LayoutState& layoutState)
{
    auto& geometry = layoutState.geometryForBox(box);
    return geometry.horizontalMarginBorderAndPadding();
}

LayoutUnit logicalWidthForType(const ElementBox& box, LayoutIntegration::LogicalWidthType type, LayoutState& layoutState)
{
    auto constraints = IntrinsicWidthConstraints { };
    if (box.hasInFlowOrFloatingChild())
        constraints = LayoutContext::createFormattingContext(box, layoutState)->computedIntrinsicWidthConstraints();
    switch (type) {
    case LayoutIntegration::LogicalWidthType::MinContent:
        return constraints.minimum;
    case LayoutIntegration::LogicalWidthType::MaxContent:
        return constraints.maximum;
    case LayoutIntegration::LogicalWidthType::MinContentContribution:
        return constraints.minimum + horizontalMarginBorderAndPadding(box, layoutState);
    case LayoutIntegration::LogicalWidthType::MaxContentContribution:
        return constraints.maximum + horizontalMarginBorderAndPadding(box, layoutState);
    }
    RELEASE_ASSERT_NOT_REACHED();
}

} // namespace

RendererFreeDocumentLayout::RendererFreeDocumentLayout(Document& document, LayoutSize viewportSize)
    : m_document(document)
    , m_viewportSize(viewportSize)
{
}

RendererFreeDocumentLayout::~RendererFreeDocumentLayout()
{
    // The state refers to the boxes; it goes first.
    m_layoutState = nullptr;
    m_boxForNode.clear();
    m_initialContainingBlock = nullptr;
    m_nodes.clear();
}

std::unique_ptr<RendererFreeDocumentLayout> RendererFreeDocumentLayout::layout(Document& document, Status& status, String& detail)
{
    auto* environment = Style::styleEnvironmentFor(document);
    if (!environment || !Style::hasViewport(document)) {
        status = Status::NoViewport;
        return nullptr;
    }
    auto viewportSize = LayoutSize { environment->layoutSizeForMediaQueries() };

    auto documentLayout = std::unique_ptr<RendererFreeDocumentLayout>(new RendererFreeDocumentLayout(document, viewportSize));
    {
        auto scope = PhaseScope { Phase::Type::TreeBuilding };
        auto builder = BoxTreeBuilder { document, documentLayout->m_boxForNode, documentLayout->m_nodes };
        documentLayout->m_initialContainingBlock = builder.build();
        if (!builder.unsupported().isNull()) {
            status = Status::Unsupported;
            detail = builder.unsupported();
            return nullptr;
        }
    }

    auto quirksMode = document.inQuirksMode() ? LayoutState::QuirksMode::Yes : document.inLimitedQuirksMode() ? LayoutState::QuirksMode::Limited : LayoutState::QuirksMode::No;
    auto logicalWidth = [documentLayout = documentLayout.get()](const ElementBox& box, LayoutIntegration::LogicalWidthType type) -> LayoutUnit {
        // The layout core passes no state to this one; every box belongs to the one state of this layout.
        return logicalWidthForType(box, type, *documentLayout->m_layoutState);
    };
    auto logicalHeight = [](const ElementBox& box, LayoutIntegration::LogicalHeightType, std::optional<LayoutUnit>, LayoutState& layoutState) -> LayoutUnit {
        // Asked only by grid and flex layout, which this driver does not build: lay the box out and take its height.
        InlineFormattingContextAdapter::layoutBoxWithOwnFormattingContext(box, layoutState);
        return layoutState.geometryForBox(box).borderBoxHeight();
    };
    auto layoutBlockInInline = [](const ElementBox&, LayoutPoint, InlineLayoutState&, LayoutState&) {
        // The box tree builder never puts a block inside an inline box (it reports the document as unsupported instead).
        RELEASE_ASSERT_NOT_REACHED();
    };
    documentLayout->m_layoutState = makeUnique<LayoutState>(document.securityOrigin(), quirksMode, BoxLayoutSettings { }, *documentLayout->m_initialContainingBlock,
        LayoutState::Type::Primary, layoutWithFormattingContextForBox, WTF::move(logicalWidth), WTF::move(logicalHeight), WTF::move(layoutBlockInInline));

    LayoutContext { *documentLayout->m_layoutState }.layout(viewportSize);
    status = Status::Ok;
    return documentLayout;
}

LayoutPoint RendererFreeDocumentLayout::absoluteBorderBoxTopLeft(const Box& box) const
{
    auto topLeft = LayoutPoint { };
    for (const Box* current = &box; !is<InitialContainingBlock>(*current); current = &FormattingContext::containingBlock(*current))
        topLeft.moveBy(Layout::BoxGeometry::borderBoxTopLeft(m_layoutState->geometryForBox(*current)));
    return topLeft;
}

const ElementBox* RendererFreeDocumentLayout::inlineFormattingContextRoot(const Box& box) const
{
    for (const ElementBox* ancestor = &box.parent(); ancestor; ancestor = is<InitialContainingBlock>(*ancestor) ? nullptr : &ancestor->parent()) {
        if (ancestor->establishesInlineFormattingContext())
            return ancestor;
    }
    return nullptr;
}

std::optional<RendererFreeDocumentLayout::BoxGeometry> RendererFreeDocumentLayout::boxGeometry(const Node& node) const
{
    auto* box = dynamicDowncast<ElementBox>(m_boxForNode.get(&node));
    if (!box || !m_layoutState->hasBoxGeometry(*box))
        return std::nullopt;
    auto& geometry = m_layoutState->geometryForBox(*box);
    auto topLeft = absoluteBorderBoxTopLeft(*box);
    return BoxGeometry {
        { topLeft, LayoutSize { geometry.borderBoxWidth(), geometry.borderBoxHeight() } },
        geometry.marginBefore(), geometry.marginEnd(), geometry.marginAfter(), geometry.marginStart(),
        geometry.borderBefore(), geometry.borderEnd(), geometry.borderAfter(), geometry.borderStart(),
        geometry.paddingBefore(), geometry.paddingEnd(), geometry.paddingAfter(), geometry.paddingStart(),
    };
}

auto RendererFreeDocumentLayout::fragments(const Node& node) const -> Vector<Fragment>
{
    Vector<Fragment> fragments;
    CheckedPtr box = m_boxForNode.get(&node);
    if (!box)
        return fragments;
    auto* root = inlineFormattingContextRoot(*box);
    auto* contentLayout = root ? m_layoutState->inlineContentLayout(*root) : nullptr;
    if (!contentLayout || !contentLayout->result)
        return fragments;
    auto rootTopLeft = absoluteBorderBoxTopLeft(*root);
    for (auto& displayBox : contentLayout->result->displayContent.boxes) {
        if (&displayBox.layoutBox() != box.get())
            continue;
        auto rect = displayBox.visualRectIgnoringBlockDirection();
        rect.moveBy(rootTopLeft);
        auto fragment = Fragment { rect, 0, 0, displayBox.lineIndex() };
        if (displayBox.isTextOrSoftLineBreak()) {
            fragment.start = displayBox.text().start();
            fragment.end = displayBox.text().end();
        }
        fragments.append(fragment);
    }
    return fragments;
}

Vector<FloatRect> RendererFreeDocumentLayout::lineBoxes(const Node& node) const
{
    Vector<FloatRect> lines;
    auto* box = dynamicDowncast<ElementBox>(m_boxForNode.get(&node));
    if (!box || !box->establishesInlineFormattingContext())
        return lines;
    auto* contentLayout = m_layoutState->inlineContentLayout(*box);
    if (!contentLayout || !contentLayout->result)
        return lines;
    auto topLeft = absoluteBorderBoxTopLeft(*box);
    for (auto& line : contentLayout->result->displayContent.lines) {
        auto rect = line.lineBoxRect();
        rect.moveBy(topLeft);
        lines.append(rect);
    }
    return lines;
}

} // namespace Layout
} // namespace WebCore
