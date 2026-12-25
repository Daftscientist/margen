// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderTreeDocumentLayout.h"

#include "DOMLayerRegistry.h"
#include "DOMRect.h"
#include "DOMRectList.h"
#include "DOMRenderLayer.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "DocumentLayoutQueries.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FrameViewStageClients.h"
#include "InlineIteratorBoxInlines.h"
#include "InlineIteratorInlineBox.h"
#include "InlineIteratorTextBox.h"
#include "LayoutAttachment.h"
#include "LayoutIntegrationLineLayout.h"
#include "LocalFrameViewLayoutContext.h"
#include "NodeRendererInlines.h"
#include "PseudoElement.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBoxInlines.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderInline.h"
#include "RenderLayoutClient.h"
#include "RenderLineBreak.h"
#include "RenderObjectInlines.h"
#include "RenderStageServices.h"
#include "RenderTableCol.h"
#include "RenderTextFragment.h"
#include "RenderTreeAsText.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "TreeBuilderStageClients.h"
#include <wtf/RefCounted.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>

namespace WebCore {

// The layout half of each family of renderers installs itself (layout/algorithms/g5).
void installRenderObjectLayoutFamily(RenderStageServices&);
void installRenderElementLayoutFamily(RenderStageServices&);
void installRenderBoxLayoutFamily(RenderStageServices&);
void installRenderBoxModelLayoutFamily(RenderStageServices&);
void installRenderBlockLayoutFamily(RenderStageServices&);
void installRenderBlockFlowLayoutFamily(RenderStageServices&);
void installLineLayoutLayoutFamily(RenderStageServices&);
void installInlineRendererLayoutFamily(RenderStageServices&);
void installRenderDeprecatedFlexibleBoxLayoutFamily(RenderStageServices&);
void installRenderFlexibleBoxLayoutFamily(RenderStageServices&);
void installRenderGridLayoutFamily(RenderStageServices&);
void installRenderTableLayoutFamily(RenderStageServices&);
void installRenderFragmentLayoutFamily(RenderStageServices&);
void installRenderReplacedLayoutFamily(RenderStageServices&);
void installNativeControlLayoutFamily(RenderStageServices&);
void installTextControlLayoutFamily(RenderStageServices&);
void installRenderLayerLayoutFamily(RenderStageServices&);
void installRenderLayerScrollableAreaLayoutFamily(RenderStageServices&);
void installSvgGeometryLayoutFamily(RenderStageServices&);
void installSVGResourceLayoutFamily(RenderStageServices&);
void installSVGTextLayoutFamily(RenderStageServices&);

namespace Layout {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTreeDocumentLayout);

namespace {

// The base layout client: a renderer lays itself out through its family.
class DocumentLayoutClient final : public RenderLayoutClient, public RefCounted<DocumentLayoutClient> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void layout(RenderElement& renderer) final { renderer.layout(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox& renderer) const final { return renderer.computeIntrinsicLogicalWidths(); }
    RefPtr<LayoutAttachment> createAttachment(RenderObject&) final { return nullptr; }
    void willDetachRenderer(RenderObject&) final { }
};

Ref<RenderStageServices> createLayoutServices()
{
    Ref services = RenderStageServices::create();
    RELEASE_ASSERT(services->installLayout(adoptRef(*new DocumentLayoutClient)) == RenderStageStatus::Ok);
    installRenderObjectLayoutFamily(services);
    installRenderElementLayoutFamily(services);
    installRenderBoxLayoutFamily(services);
    installRenderBoxModelLayoutFamily(services);
    installRenderBlockLayoutFamily(services);
    installRenderBlockFlowLayoutFamily(services);
    installLineLayoutLayoutFamily(services);
    installInlineRendererLayoutFamily(services);
    installRenderDeprecatedFlexibleBoxLayoutFamily(services);
    installRenderFlexibleBoxLayoutFamily(services);
    installRenderGridLayoutFamily(services);
    installRenderTableLayoutFamily(services);
    installRenderFragmentLayoutFamily(services);
    installRenderReplacedLayoutFamily(services);
    installNativeControlLayoutFamily(services);
    installTextControlLayoutFamily(services);
    installRenderLayerLayoutFamily(services);
    installRenderLayerScrollableAreaLayoutFamily(services);
    installSvgGeometryLayoutFamily(services);
    installSVGResourceLayoutFamily(services);
    installSVGTextLayoutFamily(services);
    installRenderTreeBuilderLayoutFamily(services);
    installFrameViewLayoutFamily(services);
    return services;
}

String describe(const RenderElement& renderer)
{
    if (RefPtr pseudoElement = dynamicDowncast<PseudoElement>(renderer.element())) {
        RefPtr host = pseudoElement->hostElement();
        return makeString("the generated content of <"_s, host ? host->localName() : nullAtom(), '>');
    }
    if (RefPtr element = renderer.element())
        return makeString('<', element->localName(), '>');
    return "an anonymous box"_s;
}

// What of a renderer's style layout cannot do on its own, or null. These need another part of the engine during layout: the
// painter, which has the pixels of an image, or the page.
ASCIILiteral unsupportedStyle(const RenderElement& renderer)
{
    auto& style = renderer.style();
    // Without a page nothing says which of these elements are on the screen, so the engine would skip the content of all of them.
    // Where content-visibility does not apply (an inline box, a table), there is nothing to skip.
    if (CheckedPtr box = dynamicDowncast<RenderBox>(renderer); box && style.contentVisibility() == ContentVisibility::Auto && isSkippedContentRoot(*box))
        return "content-visibility: auto needs a page that knows what is on the screen"_s;
    bool hasShapeImage = WTF::switchOn(style.shapeOutside(),
        [](const Style::ShapeOutside::Image&) { return true; },
        [](const auto&) { return false; }
    );
    if (renderer.isFloating() && hasShapeImage)
        return "shape-outside with an image needs a painter"_s;
    return { };
}

String unsupportedContent(const RenderView& view)
{
    for (auto& renderer : descendantsOfType<RenderElement>(view)) {
        if (auto reason = unsupportedStyle(renderer); !reason.isNull())
            return makeString(describe(renderer), ": "_s, reason);
    }
    return { };
}

// Without transforms, as boxGeometry() and the others say; script sees them (clientRects()).
FloatRect absoluteRect(const RenderObject& renderer, const FloatRect& rect)
{
    return renderer.localToAbsoluteQuad(FloatQuad { rect }, OptionSet<MapCoordinatesMode> { }).boundingBox();
}

// The first characters of a text are in a renderer of their own when the text has a ::first-letter.
void appendTextFragments(const RenderText& renderer, unsigned offsetInNode, Vector<DocumentGeometry::Fragment>& fragments)
{
    for (auto& box : InlineIterator::textBoxesFor(renderer))
        fragments.append({ absoluteRect(renderer, box.visualRectIgnoringBlockDirection()), offsetInNode + box.start(), offsetInNode + box.end(), box.lineIndex() });
}

} // namespace

std::unique_ptr<RenderTreeDocumentLayout> RenderTreeDocumentLayout::create(Document& document)
{
    if (renderStageServices(document) || renderViewOf(document))
        return nullptr;
    return std::unique_ptr<RenderTreeDocumentLayout> { new RenderTreeDocumentLayout(document) };
}

RenderTreeDocumentLayout::RenderTreeDocumentLayout(Document& document)
    : m_document(document)
    , m_services(makeUniqueWithoutFastMallocCheck<RenderTreeStageScope>(document, createLayoutServices()))
{
}

RenderTreeDocumentLayout::~RenderTreeDocumentLayout()
{
    RELEASE_ASSERT_WITH_MESSAGE(!renderViewOf(m_document.get()), "The render tree must be destroyed before its layout");
}

auto RenderTreeDocumentLayout::layout(String& detail) -> Status
{
    m_isLaidOut = false;
    CheckedPtr view = renderViewOf(m_document.get());
    if (!view)
        return Status::NoRenderTree;

    // In quirks mode <body> or the root element is as tall as the viewport, whatever its style says. (The page's frame view
    // does this in LocalFrameView::willDoLayout.)
    auto size = view->frameView().layoutSize();
    if (auto before = std::exchange(m_viewportSize, size); before && *before != size) {
        RefPtr documentElement = m_document->documentElement();
        CheckedPtr rootBox = documentElement ? documentElement->renderBox() : nullptr;
        RefPtr body = m_document->bodyOrFrameset();
        CheckedPtr bodyBox = rootBox && body ? body->renderBox() : nullptr;
        if (bodyBox && bodyBox->stretchesToViewport())
            bodyBox->setChildNeedsLayout();
        else if (rootBox && rootBox->stretchesToViewport())
            rootBox->setChildNeedsLayout();
    }

    // Through the document's update driver: it brings the styles up to date, lays out, and resolves the styles again that depend
    // on where a box is or how large it is, until nothing changes.
    m_document->updateLayoutIgnorePendingStylesheets();
    RELEASE_ASSERT(!view->needsLayout());

    // A box gets such a style when style is resolved. It can lose it without that: the element is removed.
    if (auto styleUpdates = m_document->styleRecalcCount(); m_checkedStyleUpdates != styleUpdates || !m_unsupported.isNull()) {
        m_checkedStyleUpdates = styleUpdates;
        m_unsupported = unsupportedContent(*view);
    }
    if (!m_unsupported.isNull()) {
        detail = m_unsupported;
        return Status::Unsupported;
    }
    m_isLaidOut = true;
    return Status::Ok;
}

bool RenderTreeDocumentLayout::hasCurrentLayout() const
{
    if (!m_isLaidOut)
        return false;
    // The DOM takes the renderers of a removed node out of the tree at once. The boxes around them then wait for a layout, and
    // their lines may still name what is gone.
    CheckedPtr view = renderViewOf(m_document.get());
    return view && !view->frameView().layoutContext().needsLayout();
}

bool RenderTreeDocumentLayout::isLaidOut(const Node& node) const
{
    if (&node.document() != m_document.ptr() || !hasCurrentLayout())
        return false;
    // Layout leaves out what is inside an element with content-visibility: hidden.
    CheckedPtr renderer = node.renderer();
    return !renderer || !renderer->isSkippedContent();
}

auto RenderTreeDocumentLayout::boxGeometry(const Node& node) const -> std::optional<BoxGeometry>
{
    if (!isLaidOut(node) || !is<Element>(node))
        return std::nullopt;
    CheckedPtr renderer = dynamicDowncast<RenderBoxModelObject>(node.renderer());
    // A table column has a renderer for its style, and no box.
    if (!renderer || is<RenderTableCol>(*renderer))
        return std::nullopt;

    auto borderBox = LayoutRect { };
    if (CheckedPtr box = dynamicDowncast<RenderBox>(*renderer))
        borderBox = LayoutRect { absoluteRect(*box, FloatRect { box->borderBoxRect() }) };
    else if (auto pieces = fragments(node); !pieces.isEmpty()) {
        // An inline box has a piece on each of its lines.
        auto bounds = pieces.first().rect;
        for (auto& piece : pieces)
            bounds.uniteEvenIfEmpty(piece.rect);
        borderBox = LayoutRect { bounds };
    }
    return BoxGeometry {
        borderBox,
        renderer->marginTop(), renderer->marginRight(), renderer->marginBottom(), renderer->marginLeft(),
        renderer->borderTop(), renderer->borderRight(), renderer->borderBottom(), renderer->borderLeft(),
        // For a table cell, without the space that aligns its content vertically, which layout adds to its padding.
        renderer->computedCSSPaddingTop(), renderer->computedCSSPaddingRight(), renderer->computedCSSPaddingBottom(), renderer->computedCSSPaddingLeft(),
    };
}

auto RenderTreeDocumentLayout::fragments(const Node& node) const -> Vector<Fragment>
{
    Vector<Fragment> fragments;
    CheckedPtr renderer = isLaidOut(node) ? node.renderer() : nullptr;
    if (!renderer)
        return fragments;

    if (CheckedPtr text = dynamicDowncast<RenderText>(*renderer)) {
        unsigned offsetInNode = 0;
        if (CheckedPtr remainder = dynamicDowncast<RenderTextFragment>(*text)) {
            offsetInNode = remainder->start();
            if (CheckedPtr firstLetter = remainder->firstLetter()) {
                if (CheckedPtr firstLetterText = dynamicDowncast<RenderText>(firstLetter->firstChild()))
                    appendTextFragments(*firstLetterText, 0, fragments);
            }
        }
        appendTextFragments(*text, offsetInNode, fragments);
        return fragments;
    }

    if (CheckedPtr inlineRenderer = dynamicDowncast<RenderInline>(*renderer)) {
        for (auto box = InlineIterator::lineLeftmostInlineBoxFor(*inlineRenderer); box; box.traverseInlineBoxLineRightward())
            fragments.append({ absoluteRect(*renderer, box->visualRectIgnoringBlockDirection()), 0, 0, box->lineIndex() });
        return fragments;
    }

    // A line break, or a box that is on a line as a whole.
    if (CheckedPtr box = dynamicDowncast<RenderBox>(*renderer)) {
        if (auto onLine = InlineIterator::boxFor(*box))
            fragments.append({ absoluteRect(*box, FloatRect { box->borderBoxRect() }), 0, 0, onLine->lineIndex() });
    } else if (CheckedPtr lineBreak = dynamicDowncast<RenderLineBreak>(*renderer)) {
        if (auto onLine = InlineIterator::boxFor(*lineBreak))
            fragments.append({ absoluteRect(*lineBreak, onLine->visualRectIgnoringBlockDirection()), 0, 0, onLine->lineIndex() });
    }
    return fragments;
}

Vector<FloatRect> RenderTreeDocumentLayout::lineBoxes(const Node& node) const
{
    CheckedPtr block = isLaidOut(node) ? dynamicDowncast<RenderBlockFlow>(node.renderer()) : nullptr;
    if (!block || !is<Element>(node) || !block->inlineLayout())
        return { };
    auto rootInlineBox = block->inlineLayout()->firstRootInlineBox();
    if (!rootInlineBox)
        return { };
    return WTF::map(rootInlineBox->modernPath().inlineContent().displayContent().lines, [&](auto& line) {
        return absoluteRect(*block, line.lineBoxRect());
    });
}

Vector<FloatRect> RenderTreeDocumentLayout::clientRects(const Node& node) const
{
    RefPtr element = isLaidOut(node) ? dynamicDowncast<Element>(const_cast<Node&>(node)) : nullptr;
    if (!element)
        return { };
    Ref list = DOMLayerRegistry::render().layoutQueries(m_document).clientRects(*element);
    return Vector<FloatRect>(list->length(), [&](size_t index) {
        return list->item(index)->toFloatRect();
    });
}

auto RenderTreeDocumentLayout::elementMetrics(const Node& node) const -> std::optional<ElementMetrics>
{
    RefPtr element = isLaidOut(node) ? dynamicDowncast<Element>(const_cast<Node&>(node)) : nullptr;
    if (!element)
        return std::nullopt;
    // What Element's own members ask, without the update they make first: these are the values of the last layout.
    auto& queries = DOMLayerRegistry::render().layoutQueries(m_document);
    return ElementMetrics {
        queries.boundingClientRect(*element),
        queries.offsetParent(*element),
        queries.offsetLeft(*element), queries.offsetTop(*element), queries.offsetWidth(*element), queries.offsetHeight(*element),
        queries.clientLeft(*element), queries.clientTop(*element), queries.clientWidth(*element), queries.clientHeight(*element),
        queries.scrollWidth(*element), queries.scrollHeight(*element),
    };
}

String RenderTreeDocumentLayout::dump() const
{
    if (!hasCurrentLayout())
        return { };
    return externalRepresentation(*renderViewOf(m_document.get()), { });
}

} // namespace Layout
} // namespace WebCore
