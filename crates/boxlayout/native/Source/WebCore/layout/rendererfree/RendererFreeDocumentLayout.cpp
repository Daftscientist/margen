// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RendererFreeDocumentLayout.h"

#include "BlockFormattingState.h"
#include "CachedImage.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FontCascade.h"
#include "FontCascadeInlines.h"
#include "FormattingContext.h"
#include "FormattingGeometry.h"
#include "HTMLElement.h"
#include "HTMLImageElement.h"
#include "HTMLNames.h"
#include "HTMLParserIdioms.h"
#include "HTMLTableCellElement.h"
#include "HTMLTableColElement.h"
#include "HTMLTableElement.h"
#include "InlineDisplayContent.h"
#include "InlineFormattingContext.h"
#include "InlineFormattingContextAdapter.h"
#include "LayoutBoxGeometry.h"
#include "LayoutBoxInlines.h"
#include "LayoutChildIterator.h"
#include "LayoutContext.h"
#include "LayoutElementBox.h"
#include "LayoutInitialContainingBlock.h"
#include "LayoutInlineTextBox.h"
#include "LayoutIntegrationFormattingContextLayout.h"
#include "LayoutPhase.h"
#include "LayoutState.h"
#include "NodeTraversal.h"
#include "OtherSpaceSeparators.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleContainmentCheckerInlines.h"
#include "StyleEnvironment.h"
#include "StyleImageOrientation.h"
#include "StyleStandaloneViewport.h"
#include "Text.h"
#include "TextRun.h"
#include "TextUtil.h"
#include <algorithm>
#include <wtf/StackCheck.h>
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
            &HTMLNames::videoTag, &HTMLNames::audioTag, &HTMLNames::frameTag, &HTMLNames::framesetTag, &HTMLNames::embedTag, &HTMLNames::objectTag, &HTMLNames::inputTag,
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

    // The nodes that make boxes as children of `parent`, in order: elements and text. An element with display: contents
    // makes no box and its children take its place; an element with display: none (or no style) makes none.
    using Items = Vector<Ref<Node>>;
    static Items itemsOf(const ContainerNode& parent)
    {
        Items items;
        for (RefPtr<Node> node = parent.firstChild(); node;) {
            auto isContents = false;
            if (RefPtr element = dynamicDowncast<Element>(*node)) {
                auto* style = resolvedStyle(*element);
                isContents = style && style->display() == Style::DisplayType::Contents;
                // An <embed> without src and type is one that has a display and no box.
                if (style && !isContents && element->rendererIsNeeded(*style))
                    items.append(*element);
            } else if (is<Text>(*node))
                items.append(*node);
            node = isContents ? NodeTraversal::next(*node, &parent) : NodeTraversal::nextSkippingChildren(*node, &parent);
        }
        return items;
    }

    // The display of an element item, or nothing for text.
    static std::optional<Style::DisplayType> displayOf(Node& node)
    {
        RefPtr element = dynamicDowncast<Element>(node);
        if (!element)
            return std::nullopt;
        auto* style = resolvedStyle(*element);
        return style ? std::optional { style->display().value } : std::nullopt;
    }

    static bool isWhitespaceText(Node& node)
    {
        auto* text = dynamicDowncast<Text>(node);
        return text && text->containsOnlyASCIIWhitespace();
    }

    static bool isInternalTableDisplay(Style::DisplayType display)
    {
        return display == Style::DisplayType::TableRowGroup || display == Style::DisplayType::TableHeaderGroup
            || display == Style::DisplayType::TableFooterGroup || display == Style::DisplayType::TableRow
            || display == Style::DisplayType::TableCell || display == Style::DisplayType::TableColumnGroup
            || display == Style::DisplayType::TableColumn || display == Style::DisplayType::TableCaption;
    }

    static bool isInternalTablePart(Node& node)
    {
        auto display = displayOf(node);
        return display && isInternalTableDisplay(*display);
    }

    // The boxes the children of `parent` make, appended to `children`.
    void appendChildren(const ContainerNode& parent, const ElementBox& parentBox, bool parentIsInlineBox, Children& children)
    {
        appendItems(itemsOf(parent), parentBox, parentIsInlineBox, children);
    }

    // The boxes `items` make as children of `parentBox`. A run of internal table parts outside a table (a table row or
    // cell whose parent is not a table, as with display: table-cell on a div) is wrapped in an anonymous table (CSS 2
    // 17.2.1, rule 3); the white space between the parts belongs to the run.
    void appendItems(const Items& items, const ElementBox& parentBox, bool parentIsInlineBox, Children& children)
    {
        for (size_t index = 0; index < items.size() && m_unsupported.isNull();) {
            if (!isInternalTablePart(items[index])) {
                appendItem(items[index++], parentBox, parentIsInlineBox, children);
                continue;
            }
            auto last = index;
            for (auto next = index; next < items.size() && (isInternalTablePart(items[next]) || isWhitespaceText(items[next])); ++next) {
                if (isInternalTablePart(items[next]))
                    last = next;
            }
            Items run;
            for (auto runIndex = index; runIndex <= last; ++runIndex)
                run.append(items[runIndex]);
            index = last + 1;
            // The anonymous table is inline-level when its parent is an inline box, block-level otherwise.
            auto anonymousTableStyle = Style::ComputedStyle::createAnonymousStyleWithDisplay(parentBox.style(), parentIsInlineBox ? Style::DisplayType::InlineTable : Style::DisplayType::BlockTable);
            appendTable(nullptr, WTF::move(anonymousTableStyle), run, parentBox, parentIsInlineBox, children);
        }
    }

    void appendItem(Node& node, const ElementBox& parentBox, bool parentIsInlineBox, Children& children)
    {
        if (RefPtr element = dynamicDowncast<Element>(node))
            appendElement(*element, parentBox, parentIsInlineBox, children);
        else if (RefPtr text = dynamicDowncast<Text>(node))
            appendText(*text, parentBox, parentIsInlineBox, children);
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
        // The building nests as deep as the document, which can be any depth.
        if (!m_stackCheck.isSafeToRecurse())
            return fail(element, "too many elements are inside each other"_s);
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
        if (reportIfUnsupported(element, *style))
            return;
        if (isReplaced(element))
            return appendReplaced(element, *style, parentIsInlineBox, children);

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

        if (display == Style::DisplayType::BlockTable || display == Style::DisplayType::InlineTable)
            return appendTable(&element, Style::ComputedStyle::clone(*style), itemsOf(element), parentBox, parentIsInlineBox, children);

        auto isSupportedDisplay = display == Style::DisplayType::BlockFlow
            || display == Style::DisplayType::BlockFlowRoot
            || display == Style::DisplayType::BlockFlowListItem
            || display == Style::DisplayType::InlineFlow
            || display == Style::DisplayType::InlineFlowRoot;
        if (!isSupportedDisplay)
            return fail(element, "flex, grid, multi-column and ruby layout are not laid out without the render tree yet"_s);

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

    static bool bothSizesAreGiven(const Style::ComputedStyle& style)
    {
        return style.logicalWidth().tryFixed() && style.logicalHeight().tryFixed();
    }

    // The natural size of an image in a document that was given a requester for its images, as RenderImage reads
    // it from the image resource. An image that is still loading, that failed or that names no file takes no room. Null for
    // an SVG image that has only a ratio: its size is then its container's, which the layout core does not work out.
    struct NaturalImageSize {
        LayoutSize size;
        // An SVG image without a viewBox may have a size and no ratio.
        bool hasRatio { false };
    };
    static std::optional<NaturalImageSize> naturalImageSize(HTMLImageElement& image, const Style::ComputedStyle& style)
    {
        RefPtr resource = image.cachedImage();
        if (!resource || resource->isLoading() || resource->errorOccurred())
            return NaturalImageSize { };
        float intrinsicWidth = 0;
        float intrinsicHeight = 0;
        FloatSize ratio;
        resource->computeIntrinsicDimensions(intrinsicWidth, intrinsicHeight, ratio);
        if (!intrinsicWidth && !intrinsicHeight && !ratio.isEmpty())
            return std::nullopt;
        LayoutSize size = resource->unclampedImageSize({ Style::toPlatform(style.imageOrientation()) }, style.usedZoom(), CachedImage::IntrinsicSize, image.imageDevicePixelRatio());
        return NaturalImageSize { size, !size.isEmpty() && !ratio.isEmpty() };
    }

    // The ratio of a natural size, for a box that keeps it. A layout unit holds 1/64 at the least, so that is the ratio of anything
    // narrower; the layout core works from the size itself (FormattingGeometry::usedReplacedContentSize).
    static std::optional<LayoutUnit> ratioOf(LayoutSize size)
    {
        if (size.isEmpty())
            return std::nullopt;
        return std::max(size.width() / size.height(), LayoutUnit { LayoutUnit::epsilon() });
    }

    // Whether the layout core resolves percentages of the height of the element's containing block as CSS 2 10.5 asks: against a
    // height that is given, or as auto when the height follows from the content.
    static bool percentageHeightsAreKnown(const Element& element, const Style::ComputedStyle& style)
    {
        if (style.hasOutOfFlowPosition())
            return true; // The containing block is laid out before the box.
        if (element.document().inQuirksMode())
            return false; // They look for a height further up the tree.
        for (RefPtr ancestor = element.parentElement(); ancestor; ancestor = ancestor->parentElement()) {
            auto* ancestorStyle = resolvedStyle(*ancestor);
            if (!ancestorStyle)
                return false;
            Style::DisplayType display = ancestorStyle->display().value;
            if (display == Style::DisplayType::Contents || display == Style::DisplayType::InlineFlow)
                continue;
            if (isInternalTableDisplay(display) || display == Style::DisplayType::BlockTable || display == Style::DisplayType::InlineTable)
                return false;
            auto& height = ancestorStyle->logicalHeight();
            if (height.isAuto())
                return !ancestorStyle->hasOutOfFlowPosition() || ancestorStyle->logicalTop().isAuto() || ancestorStyle->logicalBottom().isAuto();
            return height.isFixed() && ancestorStyle->boxSizing() == BoxSizing::ContentBox && ancestorStyle->logicalMinHeight().isAuto() && ancestorStyle->logicalMaxHeight().isNone();
        }
        return false;
    }

    // Why the layout core cannot work out the size of an image that has a natural size and whose style does not give both sizes; null
    // when it can.
    static ASCIILiteral reasonImageCannotBeSized(const Element& element, const Style::ComputedStyle& style)
    {
        if (!style.writingMode().isHorizontal())
            return "an image in vertical text is laid out without the render tree only when both its width and height are given"_s;
        if (style.usedContain().containsAny({ Style::ContainValue::Size, Style::ContainValue::InlineSize }))
            return "an image with size containment is laid out without the render tree only when both its width and height are given"_s;
        auto isSupported = [](const auto& size) {
            return size.isAuto() || size.isSpecified() || size.isIntrinsic();
        };
        auto isSupportedMinimum = [](const auto& size) {
            return size.isAuto() || size.isSpecified();
        };
        auto isSupportedMaximum = [](const auto& size) {
            return size.isNone() || size.isSpecified();
        };
        if (!isSupported(style.logicalWidth()) || !isSupported(style.logicalHeight())
            || !isSupportedMinimum(style.logicalMinWidth()) || !isSupportedMinimum(style.logicalMinHeight())
            || !isSupportedMaximum(style.logicalMaxWidth()) || !isSupportedMaximum(style.logicalMaxHeight()))
            return "an image with a keyword such as stretch, or min-content as a minimum or maximum, for a size is not laid out without the render tree yet"_s;
        if ((style.logicalHeight().isPercentOrCalculated() || style.logicalMinHeight().isPercentOrCalculated() || style.logicalMaxHeight().isPercentOrCalculated())
            && !percentageHeightsAreKnown(element, style))
            return "an image with a percentage height is laid out without the render tree only in a block whose height is auto or a plain length"_s;
        return { };
    }

    // The checks every element that makes a box goes through, table parts included. Reports the element and returns
    // true when this layout cannot lay it out.
    bool reportIfUnsupported(Element& element, const Style::ComputedStyle& style)
    {
        if (element.shadowRoot()) {
            fail(element, "elements with a shadow tree are not laid out without the render tree yet"_s);
            return true;
        }
        if (needsSpecialRenderer(element) && !isUndrawnContent(element)) {
            fail(element, "form controls, media, embedded content and elements with a special renderer are not laid out without the render tree yet"_s);
            return true;
        }
        if (RefPtr image = dynamicDowncast<HTMLImageElement>(element); image && !bothSizesAreGiven(style)) {
            if (!element.document().hasOwnResourceRequester()) {
                fail(element, "an image is laid out without the render tree only when both its width and height are given, or in a window that loads images (the Load engine)"_s);
                return true;
            }
            RefPtr resource = image->cachedImage();
            bool isLoading = resource && resource->isLoading();
            if (!isLoading && (!resource || resource->errorOccurred()) && !image->altText().isEmpty()) {
                fail(element, "the alternative text of an image that did not load is not laid out without the render tree yet"_s);
                return true;
            }
            if (naturalImageSize(*image, style) == std::nullopt) {
                fail(element, "an SVG image that has a ratio but neither a width nor a height is not laid out without the render tree yet"_s);
                return true;
            }
            if (auto reason = reasonImageCannotBeSized(element, style); !reason.isNull()) {
                fail(element, reason);
                return true;
            }
        }
        // A sticky box is offset against the scrollport of its nearest scrolling ancestor, which the layout core does not
        // know about (the render tree's layers do). Fixed boxes need no scrolling: nothing here is ever scrolled, so the
        // viewport is the initial containing block, as the layout core takes it.
        if (style.position() == PositionType::Sticky) {
            fail(element, "sticky positioning is not laid out without the render tree yet"_s);
            return true;
        }
        // Columns are laid out by the render tree's fragmented flows (RenderMultiColumnFlow), which the layout core has no
        // counterpart for.
        if (style.specifiesColumns()) {
            fail(element, "multi-column layout is not laid out without the render tree yet"_s);
            return true;
        }
        // content-visibility: hidden, and auto off the screen, make the box as if it were empty. Nothing here skips content, and
        // nothing says what is on the screen.
        if (Style::ContainmentChecker { style, element }.isSkippedContentRoot()) {
            fail(element, "content-visibility is not laid out without the render tree"_s);
            return true;
        }
        return false;
    }

    // The replaced elements this layout sizes without the render tree (see reportIfUnsupported for images).
    static bool isReplaced(const Element& element)
    {
        return element.hasTagName(HTMLNames::imgTag) || element.hasTagName(HTMLNames::canvasTag) || element.hasTagName(HTMLNames::iframeTag) || isUndrawnContent(element);
    }

    // A <video>, or an <embed> or <object> with something to show. Its content is not drawn, so it is sized as the render tree sizes it
    // (RenderUndrawnContent).
    static bool isUndrawnContent(const Element& element)
    {
        return element.isHTMLUnknownElement() && element.isReplaced();
    }

    // A replaced element: one box, sized by the layout core from its natural size (CSS 2 10.3.2 and 10.6.2), with no
    // boxes for its children (a canvas's fallback content and an iframe's are not rendered). As RenderReplaced, the
    // inner display type is ignored: it is an atomic inline-level box or a block-level one.
    void appendReplaced(Element& element, const Style::ComputedStyle& style, bool parentIsInlineBox, Children& children)
    {
        auto replacedStyle = Style::ComputedStyle::clone(style);
        if (!style.display().isInlineType())
            replacedStyle.setDisplay(Style::DisplayType::BlockFlow);
        else
            replacedStyle.setDisplay(Style::DisplayType::InlineFlow);
        auto [nodeType, replacedAttributes] = [&]() -> std::pair<Box::NodeType, ElementBox::ReplacedAttributes> {
            if (element.hasTagName(HTMLNames::canvasTag)) {
                // HTMLCanvasElement::size: the width and height attributes, 300 by 150 when absent or invalid. The
                // natural ratio follows from them.
                auto dimension = [&](const QualifiedName& name, int fallback) {
                    auto value = parseHTMLNonNegativeInteger(element.attributeWithoutSynchronization(name));
                    return value ? static_cast<int>(*value) : fallback;
                };
                auto size = LayoutSize { dimension(HTMLNames::widthAttr, 300), dimension(HTMLNames::heightAttr, 150) };
                return { Box::NodeType::ReplacedElement, { size, ratioOf(size) } };
            }
            if (element.hasTagName(HTMLNames::videoTag)) {
                // A video that is not loaded: 300 by 150, in the proportions its attributes give, if they do.
                auto size = LayoutSize { 300, 150 };
                return { Box::NodeType::ReplacedElement, { size, style.aspectRatio().hasRatio() ? std::nullopt : ratioOf(size) } };
            }
            if (element.hasTagName(HTMLNames::iframeTag) || isUndrawnContent(element)) {
                // An iframe has no natural size or ratio; CSS 2 10.3.2 and 10.6.2 then give it 300 by 150, which is this
                // size without a ratio. (The layout core's IFrame node type is for the integration, where the render tree
                // sizes the iframe; here it is a plain replaced box.)
                return { Box::NodeType::ReplacedElement, { LayoutSize { 300, 150 }, std::nullopt } };
            }
            if (!bothSizesAreGiven(style)) {
                // reportIfUnsupported has asked: it has one.
                auto natural = naturalImageSize(downcast<HTMLImageElement>(element), style).value_or(NaturalImageSize { });
                // The layout core takes the proportions of an Image box's size for its ratio, so an image without one is another box.
                if (!natural.hasRatio)
                    return { Box::NodeType::ReplacedElement, { natural.size, std::nullopt } };
                return { Box::NodeType::Image, { natural.size, ratioOf(natural.size) } };
            }
            // An image with both sizes given: its natural size is never read.
            auto width = LayoutUnit { style.logicalWidth().tryFixed()->resolveZoom(style.usedZoomForLength()) };
            auto height = LayoutUnit { style.logicalHeight().tryFixed()->resolveZoom(style.usedZoomForLength()) };
            return { Box::NodeType::Image, { LayoutSize { width, height }, std::nullopt } };
        }();
        auto box = makeUnique<ElementBox>(Box::ElementAttributes { nodeType, Box::IsAnonymous::No }, WTF::move(replacedAttributes), WTF::move(replacedStyle));
        if (parentIsInlineBox && box->isBlockLevelBox() && box->isInFlow())
            return fail(element, "a block inside an inline box (a continuation in the render tree) is not laid out without the render tree yet"_s);
        setBox(element, *box);
        children.append(WTF::move(box));
    }

    // A table: the table wrapper box, which takes the table's place among its siblings, around the table box, which holds
    // the column groups and the row groups (Layout::TreeBuilder::buildTableStructure, and RenderTreeBuilder::Table for
    // the anonymous table boxes). `element` is null for an anonymous table around misparented table parts. The items
    // are the table's children; parts in the wrong place get the anonymous boxes CSS 2 17.2.1 gives them.
    void appendTable(Element* element, Style::ComputedStyle&& tableStyle, const Items& items, const ElementBox& parentBox, bool parentIsInlineBox, Children& children)
    {
        // The table wrapper box takes the table's position, float, insets and vertical margins (CSS 2 17.4); its other
        // properties inherit from the table. The horizontal margins stay on the table box, so that auto margins center
        // the table inside the wrapper, which is as wide as its containing block.
        // The element the messages name: the table, or for an anonymous table the first part it wraps.
        Ref subject = element ? *element : downcast<Element>(items.first().get());
        auto isInlineTable = tableStyle.display() == Style::DisplayType::InlineTable;
        // An inline table is an atomic inline-level box whose wrapper the line builder would have to lay out as a table
        // wrapper; the layout core has no path for that yet (the render tree lays inline tables out itself).
        if (isInlineTable)
            return fail(subject, "inline tables are not laid out without the render tree yet"_s);
        if (parentIsInlineBox)
            return fail(subject, "a table inside an inline box (a continuation in the render tree) is not laid out without the render tree yet"_s);

        auto wrapperStyle = Style::ComputedStyle::createAnonymousStyleWithDisplay(tableStyle, Style::DisplayType::BlockFlow);
        wrapperStyle.setPosition(tableStyle.position());
        wrapperStyle.setFloating(tableStyle.floating());
        wrapperStyle.setInsetBox(Style::InsetBox { tableStyle.insetBox() });
        wrapperStyle.setMarginTop(Style::MarginEdge { tableStyle.marginTop() });
        wrapperStyle.setMarginBottom(Style::MarginEdge { tableStyle.marginBottom() });
        auto wrapper = makeUnique<ElementBox>(Box::ElementAttributes { Box::NodeType::TableWrapperBox, Box::IsAnonymous::Yes }, WTF::move(wrapperStyle));

        tableStyle.setPosition(PositionType::Static);
        tableStyle.setFloating(Float::None);
        tableStyle.setMarginTop(Style::ComputedStyle::initialMarginTop());
        tableStyle.setMarginBottom(Style::ComputedStyle::initialMarginBottom());
        // As Layout::TreeBuilder: the width of an HTML table is that of its border box (RenderTable sizes every table so).
        if (is<HTMLTableElement>(element))
            tableStyle.setBoxSizing(BoxSizing::BorderBox);
        auto table = makeUnique<ElementBox>(Box::ElementAttributes { Box::NodeType::TableBox, element ? Box::IsAnonymous::No : Box::IsAnonymous::Yes }, WTF::move(tableStyle));

        auto parts = TableParts { };
        appendTableParts(items, *table, parts);
        if (!m_unsupported.isNull())
            return;
        finishTableParts(parts, subject);
        if (!m_unsupported.isNull())
            return;
        if (parts.columnGroup)
            table->appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(parts.columnGroup)));
        for (auto& section : parts.sections)
            table->appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(section)));

        if (element)
            setBox(*element, *table);
        wrapper->appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(table)));
        children.append(WTF::move(wrapper));
    }

    struct TableParts {
        std::unique_ptr<ElementBox> columnGroup;
        Vector<std::unique_ptr<ElementBox>> sections;
        // Indexes into `sections` of the first header and footer groups, which are placed first and last (CSS 2 17.2).
        std::optional<size_t> header;
        std::optional<size_t> footer;
        // The row span each cell asked for (HTML's rowspan; 0 is "to the end of the row group"), resolved once the rows
        // of its row group are known.
        Vector<std::pair<ElementBox*, unsigned>> requestedRowSpans;
    };

    // The children of a table box: one column group, then the row groups. Rows and other content outside a row group
    // go into anonymous row groups (CSS 2 17.2.1, rule 2), columns outside a column group into an anonymous one.
    void appendTableParts(const Items& items, const ElementBox& tableBox, TableParts& parts)
    {
        Items pendingRowGroupContent;
        auto flushAnonymousRowGroup = [&] {
            trimWhitespace(pendingRowGroupContent);
            if (pendingRowGroupContent.isEmpty())
                return;
            auto section = makeUnique<ElementBox>(Box::ElementAttributes { Box::NodeType::GenericElement, Box::IsAnonymous::Yes }, Style::ComputedStyle::createAnonymousStyleWithDisplay(tableBox.style(), Style::DisplayType::TableRowGroup));
            appendRowGroupContent(pendingRowGroupContent, *section, parts);
            parts.sections.append(WTF::move(section));
            pendingRowGroupContent.clear();
        };

        for (size_t index = 0; index < items.size() && m_unsupported.isNull(); ++index) {
            auto& item = items[index];
            auto display = displayOf(item);
            if (!display || !isTableGroupOrColumnDisplay(*display)) {
                if (display == Style::DisplayType::TableCaption)
                    return fail(downcast<Element>(item.get()), "table captions are not laid out without the render tree yet"_s);
                pendingRowGroupContent.append(item);
                continue;
            }
            flushAnonymousRowGroup();
            Ref element = downcast<Element>(item.get());
            auto& style = *resolvedStyle(element);
            if (reportIfUnsupported(element, style))
                return;
            if (*display == Style::DisplayType::TableColumnGroup || *display == Style::DisplayType::TableColumn) {
                if (parts.columnGroup && (*display == Style::DisplayType::TableColumnGroup || !parts.columnGroup->isAnonymous()))
                    return fail(element, "a table with more than one column group is not laid out without the render tree yet"_s);
                if (!parts.sections.isEmpty())
                    return fail(element, "table columns after the row groups are not laid out without the render tree yet"_s);
                if (*display == Style::DisplayType::TableColumnGroup) {
                    parts.columnGroup = makeUnique<ElementBox>(elementAttributes(element), Style::ComputedStyle::clone(style));
                    for (auto& column : itemsOf(element)) {
                        if (displayOf(column) == Style::DisplayType::TableColumn)
                            parts.columnGroup->appendChild(makeColumn(downcast<Element>(column.get())));
                    }
                    continue;
                }
                if (!parts.columnGroup)
                    parts.columnGroup = makeUnique<ElementBox>(Box::ElementAttributes { Box::NodeType::GenericElement, Box::IsAnonymous::Yes }, Style::ComputedStyle::createAnonymousStyleWithDisplay(tableBox.style(), Style::DisplayType::TableColumnGroup));
                parts.columnGroup->appendChild(makeColumn(element));
                continue;
            }
            auto section = makeUnique<ElementBox>(elementAttributes(element), Style::ComputedStyle::clone(style));
            appendRowGroupContent(itemsOf(element), *section, parts);
            if (*display == Style::DisplayType::TableHeaderGroup && !parts.header)
                parts.header = parts.sections.size();
            else if (*display == Style::DisplayType::TableFooterGroup && !parts.footer)
                parts.footer = parts.sections.size();
            setBox(element, *section);
            parts.sections.append(WTF::move(section));
        }
        flushAnonymousRowGroup();
    }

    static bool isTableGroupOrColumnDisplay(Style::DisplayType display)
    {
        return display == Style::DisplayType::TableRowGroup || display == Style::DisplayType::TableHeaderGroup
            || display == Style::DisplayType::TableFooterGroup || display == Style::DisplayType::TableColumnGroup
            || display == Style::DisplayType::TableColumn;
    }

    // A column, with the width and span of an HTML <col> (as Layout::TreeBuilder sets them).
    UniqueRef<Box> makeColumn(Element& element)
    {
        // A column makes no box of its own (it only sizes the grid), so none of the checks of reportIfUnsupported apply.
        auto column = makeUniqueRef<ElementBox>(elementAttributes(element), Style::ComputedStyle::clone(*resolvedStyle(element)));
        if (RefPtr columnElement = dynamicDowncast<HTMLTableColElement>(element)) {
            auto width = columnElement->width();
            if (!width.isEmpty())
                column->setColumnWidth(parseHTMLInteger(width).value_or(0));
            if (columnElement->span() > 1)
                column->setColumnSpan(columnElement->span());
        }
        return column;
    }

    // White space at the start and end of a run of content that anonymous table boxes wrap is not part of the table
    // (CSS 2 17.2.1, rule 1).
    static void trimWhitespace(Items& items)
    {
        while (!items.isEmpty() && isWhitespaceText(items.last()))
            items.removeLast();
        size_t leading = 0;
        while (leading < items.size() && isWhitespaceText(items[leading]))
            ++leading;
        items.removeAt(0, leading);
    }

    // The rows of a row group. Content between rows goes into anonymous rows.
    void appendRowGroupContent(const Items& items, ElementBox& section, TableParts& parts)
    {
        Items pendingRowContent;
        auto flushAnonymousRow = [&] {
            trimWhitespace(pendingRowContent);
            if (pendingRowContent.isEmpty())
                return;
            auto row = makeUnique<ElementBox>(Box::ElementAttributes { Box::NodeType::GenericElement, Box::IsAnonymous::Yes }, Style::ComputedStyle::createAnonymousStyleWithDisplay(section.style(), Style::DisplayType::TableRow));
            appendRowContent(pendingRowContent, *row, parts);
            section.appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(row)));
            pendingRowContent.clear();
        };
        for (auto& item : items) {
            if (!m_unsupported.isNull())
                return;
            if (displayOf(item) != Style::DisplayType::TableRow) {
                pendingRowContent.append(item);
                continue;
            }
            flushAnonymousRow();
            Ref element = downcast<Element>(item.get());
            if (reportIfUnsupported(element, *resolvedStyle(element)))
                return;
            auto row = makeUnique<ElementBox>(elementAttributes(element), Style::ComputedStyle::clone(*resolvedStyle(element)));
            appendRowContent(itemsOf(element), *row, parts);
            setBox(element, *row);
            section.appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(row)));
        }
        flushAnonymousRow();
    }

    // The cells of a row. Content between cells goes into anonymous cells, which lay it out as block containers do.
    void appendRowContent(const Items& items, ElementBox& row, TableParts& parts)
    {
        Items pendingCellContent;
        auto flushAnonymousCell = [&] {
            trimWhitespace(pendingCellContent);
            if (pendingCellContent.isEmpty())
                return;
            auto cell = makeUnique<ElementBox>(Box::ElementAttributes { Box::NodeType::GenericElement, Box::IsAnonymous::Yes }, Style::ComputedStyle::createAnonymousStyleWithDisplay(row.style(), Style::DisplayType::TableCell));
            Children cellChildren;
            appendItems(pendingCellContent, *cell, false, cellChildren);
            attachChildren(*cell, WTF::move(cellChildren));
            row.appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(cell)));
            pendingCellContent.clear();
        };
        for (auto& item : items) {
            if (!m_unsupported.isNull())
                return;
            if (displayOf(item) != Style::DisplayType::TableCell) {
                pendingCellContent.append(item);
                continue;
            }
            flushAnonymousCell();
            Ref element = downcast<Element>(item.get());
            if (reportIfUnsupported(element, *resolvedStyle(element)))
                return;
            auto cell = makeUnique<ElementBox>(elementAttributes(element), Style::ComputedStyle::clone(*resolvedStyle(element)));
            // As Layout::TreeBuilder: the spans of HTML cells.
            if (RefPtr cellElement = dynamicDowncast<HTMLTableCellElement>(element.get())) {
                if (cellElement->colSpan() > 1)
                    cell->setColumnSpan(cellElement->colSpan());
                if (cellElement->rowSpan() != 1)
                    parts.requestedRowSpans.append({ cell.get(), cellElement->rowSpan() });
            }
            Children cellChildren;
            appendChildren(element, *cell, false, cellChildren);
            if (!m_unsupported.isNull())
                return;
            attachChildren(*cell, WTF::move(cellChildren));
            setBox(element, *cell);
            row.appendChild(makeUniqueRefFromNonNullUniquePtr(WTF::move(cell)));
        }
        flushAnonymousCell();
    }

    // Puts the header group first and the footer group last, resolves the row spans against the rows of each row group,
    // and fills the rows that have fewer cells than the widest one with anonymous cells (the "missing cells" of CSS 2
    // 17.5, as Layout::TreeBuilder::buildTableStructure does), since the table formatting context reads every slot of
    // its grid.
    void finishTableParts(TableParts& parts, const Element& table)
    {
        if (parts.footer && *parts.footer != parts.sections.size() - 1) {
            auto footer = WTF::move(parts.sections[*parts.footer]);
            parts.sections.removeAt(*parts.footer);
            parts.sections.append(WTF::move(footer));
            if (parts.header && *parts.header > *parts.footer)
                --*parts.header;
        }
        if (parts.header && *parts.header) {
            auto header = WTF::move(parts.sections[*parts.header]);
            parts.sections.removeAt(*parts.header);
            parts.sections.insert(0, WTF::move(header));
        }

        // A row group with no rows has nothing for the grid; it makes no box (the table formatting context sizes every
        // row group from its rows).
        parts.sections.removeAllMatching([&](auto& section) {
            if (section->firstChild())
                return false;
            if (!section->isAnonymous())
                m_boxForNode.removeIf([&](auto& entry) { return entry.value.get() == section.get(); });
            return true;
        });

        HashMap<const Box*, unsigned> requestedRowSpan;
        for (auto& [cell, span] : parts.requestedRowSpans)
            requestedRowSpan.add(cell, span);

        // The places of the grid the cells take, for each row of each row group, as TableGrid::appendCell places them: a cell
        // starts in the first free place of its row, and may run into a cell that spans rows from above.
        size_t columnCount = 0;
        Vector<Vector<Vector<bool>>> takenSlotsPerSection;
        for (auto& section : parts.sections) {
            Vector<ElementBox*> rows;
            for (auto* row = section->firstChild(); row; row = row->nextSibling())
                rows.append(const_cast<ElementBox*>(&downcast<ElementBox>(*row)));
            Vector<Vector<bool>> takenSlots(rows.size());
            for (size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
                size_t column = 0;
                for (auto* cell = rows[rowIndex]->firstChild(); cell; cell = cell->nextSibling()) {
                    auto& cellBox = const_cast<Box&>(*cell);
                    auto rowsLeft = rows.size() - rowIndex;
                    auto span = requestedRowSpan.contains(&cellBox) ? requestedRowSpan.get(&cellBox) : 1u;
                    auto usedSpan = !span ? rowsLeft : std::min<size_t>(span, rowsLeft);
                    if (usedSpan > 1)
                        cellBox.setRowSpan(usedSpan);
                    auto isTaken = [&] {
                        return column < takenSlots[rowIndex].size() && takenSlots[rowIndex][column];
                    };
                    while (isTaken())
                        ++column;
                    auto endColumn = column + cellBox.columnSpan();
                    for (size_t spanned = 0; spanned < usedSpan; ++spanned) {
                        auto& taken = takenSlots[rowIndex + spanned];
                        while (taken.size() < endColumn)
                            taken.append(false);
                        for (auto spannedColumn = column; spannedColumn < endColumn; ++spannedColumn)
                            taken[spannedColumn] = true;
                    }
                    columnCount = std::max(columnCount, endColumn);
                    ++column;
                }
            }
            takenSlotsPerSection.append(WTF::move(takenSlots));
        }

        if (!columnCount) {
            if (!parts.sections.isEmpty())
                return fail(table, "a table with rows but no cells is not laid out without the render tree yet"_s);
            return;
        }
        for (size_t sectionIndex = 0; sectionIndex < parts.sections.size(); ++sectionIndex) {
            size_t rowIndex = 0;
            for (auto* row = parts.sections[sectionIndex]->firstChild(); row; row = row->nextSibling(), ++rowIndex) {
                auto& rowBox = const_cast<ElementBox&>(downcast<ElementBox>(*row));
                size_t takenSlotCount = std::ranges::count(takenSlotsPerSection[sectionIndex][rowIndex], true);
                for (auto missing = columnCount - takenSlotCount; missing; --missing)
                    rowBox.appendChild(makeUniqueRef<ElementBox>(Box::ElementAttributes { Box::NodeType::GenericElement, Box::IsAnonymous::Yes }, Style::ComputedStyle::createAnonymousStyleWithDisplay(rowBox.style(), Style::DisplayType::TableCell)));
            }
        }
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
    StackCheck m_stackCheck;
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

    documentLayout->m_layoutState->setReportsUnsupportedBoxes();
    LayoutContext { *documentLayout->m_layoutState }.layout(viewportSize);
    detail = documentLayout->whyLayoutIsIncomplete();
    if (!detail.isNull()) {
        status = Status::Unsupported;
        return nullptr;
    }
    status = Status::Ok;
    return documentLayout;
}

// Null when every box has its geometry. Otherwise the element whose box layout could not do, and why, as BoxTreeBuilder::fail() says it.
String RendererFreeDocumentLayout::whyLayoutIsIncomplete() const
{
    auto describe = [&](const Box& unsupportedBox, ASCIILiteral reason) {
        // An anonymous box has the name of the element it is in.
        for (const Box* box = &unsupportedBox; !is<InitialContainingBlock>(*box); box = &box->parent()) {
            for (auto& node : m_nodes) {
                if (RefPtr element = dynamicDowncast<Element>(node.get()); element && m_boxForNode.get(element.get()) == box)
                    return makeString('<', element->localName(), ">: "_s, reason);
            }
        }
        return makeString("the document: "_s, reason);
    };
    if (auto& unsupportedBox = m_layoutState->unsupportedBox())
        return describe(unsupportedBox->box, unsupportedBox->reason);
    for (auto& node : m_nodes) {
        CheckedPtr box = m_boxForNode.get(node.ptr());
        if (box && is<ElementBox>(*box) && !m_layoutState->hasBoxGeometry(*box))
            return describe(*box, "its box was not laid out"_s);
    }
    return { };
}

LayoutPoint RendererFreeDocumentLayout::absoluteBorderBoxTopLeft(const Box& box) const
{
    auto topLeft = LayoutPoint { };
    for (const Box* current = &box; !is<InitialContainingBlock>(*current); current = &FormattingGeometry::boxPositionIsRelativeTo(*current))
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

// The margins of the box itself. Its geometry has what is left of them after collapsing with other boxes' margins.
static UsedVerticalMargin::NonCollapsedValues ownVerticalMargins(const LayoutState& layoutState, const ElementBox& box)
{
    // A table's vertical margins are on its wrapper box (see BoxTreeBuilder::appendTable).
    auto& marginBox = box.isTableBox() ? box.parent() : box;
    for (auto* root = marginBox.isInitialContainingBlock() ? nullptr : &marginBox.parent(); root; root = root->isInitialContainingBlock() ? nullptr : &root->parent()) {
        if (!root->establishesFormattingContext())
            continue;
        if (root->establishesBlockFormattingContext() && layoutState.hasFormattingState(*root)) {
            auto& formattingState = layoutState.formattingStateForBlockFormattingContext(*root);
            if (formattingState.hasUsedVerticalMargin(marginBox))
                return formattingState.usedVerticalMargin(marginBox).nonCollapsedValues;
        }
        break;
    }
    auto& geometry = layoutState.geometryForBox(marginBox);
    return { geometry.marginBefore(), geometry.marginAfter() };
}

std::optional<RendererFreeDocumentLayout::BoxGeometry> RendererFreeDocumentLayout::boxGeometry(const Node& node) const
{
    auto* box = dynamicDowncast<ElementBox>(m_boxForNode.get(&node));
    if (!box || !m_layoutState->hasBoxGeometry(*box))
        return std::nullopt;
    auto& geometry = m_layoutState->geometryForBox(*box);
    auto topLeft = absoluteBorderBoxTopLeft(*box);
    auto verticalMargins = ownVerticalMargins(*m_layoutState, *box);
    auto paddingBefore = geometry.paddingBefore();
    auto paddingAfter = geometry.paddingAfter();
    if (box->isTableCell()) {
        // Layout adds the space that aligns the content of the cell vertically to its padding.
        auto containingBlockWidth = m_layoutState->geometryForBox(FormattingContext::containingBlock(*box)).contentBoxWidth();
        paddingBefore = Style::evaluate<LayoutUnit>(box->style().paddingBefore(), containingBlockWidth, box->style().usedZoomForLength());
        paddingAfter = Style::evaluate<LayoutUnit>(box->style().paddingAfter(), containingBlockWidth, box->style().usedZoomForLength());
    } else if (box->isTableBody() || box->isTableHeader() || box->isTableFooter() || box->isTableRow()) {
        // Row groups and rows have no padding (CSS 2 17.5); the table's border spacing is kept there.
        paddingBefore = { };
        paddingAfter = { };
    }
    return BoxGeometry {
        { topLeft, LayoutSize { geometry.borderBoxWidth(), geometry.borderBoxHeight() } },
        verticalMargins.before, geometry.marginEnd(), verticalMargins.after, geometry.marginStart(),
        geometry.borderBefore(), geometry.borderEnd(), geometry.borderAfter(), geometry.borderStart(),
        paddingBefore, geometry.paddingEnd(), paddingAfter, geometry.paddingStart(),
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

std::optional<LayoutRect> RendererFreeDocumentLayout::absoluteBorderBox(const Box& box) const
{
    // An inline box is in pieces on its lines; only boxes with one rectangle have one here.
    if (!is<ElementBox>(box) || box.isInlineBox() || !m_layoutState->hasBoxGeometry(box))
        return std::nullopt;
    auto& geometry = m_layoutState->geometryForBox(box);
    return LayoutRect { absoluteBorderBoxTopLeft(box), LayoutSize { geometry.borderBoxWidth(), geometry.borderBoxHeight() } };
}

Vector<FloatRect> RendererFreeDocumentLayout::clientRects(const Node& node) const
{
    CheckedPtr box = m_boxForNode.get(&node);
    if (!box || !is<Element>(node))
        return { };
    if (box->isInlineBox())
        return fragments(node).map([](auto& fragment) { return fragment.rect; });
    if (auto borderBox = absoluteBorderBox(*box))
        return { FloatRect { *borderBox } };
    return { };
}

static bool isBody(const Element& element)
{
    return element.document().bodyOrFrameset() == &element;
}

// The style that says how a box is positioned: a table's is on its wrapper box.
static const Style::ComputedStyle& positioningStyle(const Box& box)
{
    return box.isTableBox() ? box.parent().style() : box.style();
}

static bool isContainingBlockForAbsolutelyPositionedBoxes(const Box& box)
{
    return box.isContainingBlockForOutOfFlowPosition() || (box.isTableBox() && box.parent().isContainingBlockForOutOfFlowPosition());
}

// https://drafts.csswg.org/cssom-view/#dom-htmlelement-offsetparent
RefPtr<Element> RendererFreeDocumentLayout::offsetParent(const Element& element) const
{
    CheckedPtr box = m_boxForNode.get(&element);
    if (!box || element.document().documentElement() == &element || isBody(element))
        return nullptr;
    auto position = positioningStyle(*box).position();
    // A fixed box is placed against the viewport, or against an ancestor with a transform (or another property that makes it
    // the containing block).
    auto& positionedBox = box->isTableBox() ? static_cast<const Box&>(box->parent()) : *box;
    CheckedPtr fixedContainingBlock = position == PositionType::Fixed ? &FormattingContext::containingBlock(positionedBox) : nullptr;
    if (fixedContainingBlock && is<InitialContainingBlock>(*fixedContainingBlock))
        return nullptr;
    for (RefPtr ancestor = element.parentElement(); ancestor; ancestor = ancestor->parentElement()) {
        // An ancestor without a box (display: contents) is not a box the element is placed in.
        CheckedPtr ancestorBox = m_boxForNode.get(ancestor.get());
        if (!ancestorBox)
            continue;
        if (fixedContainingBlock) {
            if (ancestorBox == fixedContainingBlock)
                return ancestor;
            continue;
        }
        if (isBody(*ancestor) || isContainingBlockForAbsolutelyPositionedBoxes(*ancestorBox))
            return ancestor;
        if (position == PositionType::Static && (ancestor->hasTagName(HTMLNames::tdTag) || ancestor->hasTagName(HTMLNames::thTag) || ancestor->hasTagName(HTMLNames::tableTag)))
            return ancestor;
    }
    return nullptr;
}

// Extends `area` to the right and bottom edges of `rect`, also when `rect` has no width or no height.
static void extendArea(LayoutRect& area, const LayoutRect& rect)
{
    area.shiftMaxXEdgeTo(std::max(area.maxX(), rect.maxX()));
    area.shiftMaxYEdgeTo(std::max(area.maxY(), rect.maxY()));
}

static bool endsWithHangingSpace(const InlineDisplay::Box& textBox)
{
    auto content = textBox.text().originalContent();
    if (content.isEmpty())
        return false;
    auto lastCharacter = content[content.length() - 1];
    if (lastCharacter == space || lastCharacter == tabCharacter)
        return TextUtil::shouldTrailingWhitespaceHang(textBox.style());
    return OtherSpaceSeparators::isOtherSpaceSeparator(lastCharacter) && OtherSpaceSeparators::hang(textBox.style());
}

// The scrollable overflow of `container`'s descendants that `scrollContainer` contains: their border boxes and the text
// on their lines. A descendant that clips its own overflow contributes its border box only. An out-of-flow box whose
// containing block is outside the scroll container does not count, and neither does a float that is placed in a formatting
// context outside it.
void RendererFreeDocumentLayout::addScrollableOverflow(const ElementBox& container, const ElementBox& scrollContainer, LayoutRect& area) const
{
    auto isInsideScrollContainer = [&](const Box& box) {
        for (const Box* current = &box; ; current = &current->parent()) {
            if (current == &scrollContainer)
                return true;
            if (is<InitialContainingBlock>(*current))
                return false;
        }
    };
    if (container.establishesInlineFormattingContext()) {
        if (auto* contentLayout = m_layoutState->inlineContentLayout(container); contentLayout && contentLayout->result) {
            auto topLeft = absoluteBorderBoxTopLeft(container);
            for (auto& displayBox : contentLayout->result->displayContent.boxes) {
                // The root inline box spans the line, not its content.
                if (displayBox.isRootInlineBox())
                    continue;
                auto rect = displayBox.visualRectIgnoringBlockDirection();
                if (displayBox.isText() && endsWithHangingSpace(displayBox)) {
                    // Spaces that hang at the end of a line are in the text's box, but one cannot scroll to them. The line knows where they begin.
                    auto& line = contentLayout->result->displayContent.lines[displayBox.lineIndex()];
                    rect.shiftMaxXEdgeTo(std::max(rect.x(), std::min(rect.maxX(), line.scrollableOverflow().maxX())));
                }
                rect.moveBy(topLeft);
                extendArea(area, LayoutRect { rect });
            }
        }
    }
    for (auto* child = container.firstChild(); child; child = child->nextSibling()) {
        auto* childBox = dynamicDowncast<ElementBox>(*child);
        if (!childBox)
            continue;
        if (childBox->isOutOfFlowPositioned() && !isInsideScrollContainer(FormattingContext::containingBlock(*childBox)))
            continue;
        if (childBox->isFloatingPositioned()) {
            const ElementBox* root = &container;
            while (!root->establishesFormattingContext() && !is<InitialContainingBlock>(*root))
                root = &root->parent();
            if (!isInsideScrollContainer(*root))
                continue;
        }
        // Of the boxes that are out of the flow, WebKit does not count those without a width or a height.
        if (auto borderBox = absoluteBorderBox(*childBox); borderBox && (childBox->isInFlow() || !borderBox->isEmpty()))
            extendArea(area, *borderBox);
        auto clipsOverflow = childBox->style().overflowX() != Overflow::Visible || childBox->style().overflowY() != Overflow::Visible;
        if (!clipsOverflow)
            addScrollableOverflow(*childBox, scrollContainer, area);
    }
}

// As LayoutUnit's snapSizeToPixel: the size of a box at `location` once both its edges are rounded to whole pixels.
static int snappedSize(LayoutUnit size, LayoutUnit location)
{
    return (location + size).round() - location.round();
}

auto RendererFreeDocumentLayout::elementMetrics(const Node& node) const -> std::optional<ElementMetrics>
{
    RefPtr element = dynamicDowncast<Element>(node);
    if (!element)
        return std::nullopt;
    auto metrics = ElementMetrics { };
    CheckedPtr box = m_boxForNode.get(&node);
    if (!box)
        return metrics;

    // https://drafts.csswg.org/cssom-view/#dom-element-getboundingclientrect
    auto rects = clientRects(node);
    if (!rects.isEmpty()) {
        metrics.boundingClientRect = rects.first();
        bool first = true;
        for (auto& rect : rects) {
            if (rect.isEmpty())
                continue;
            if (first)
                metrics.boundingClientRect = rect;
            else
                metrics.boundingClientRect.unite(rect);
            first = false;
        }
    }

    // RenderBoxModelObject::adjustedPositionRelativeToOffsetParent: from the offset parent's padding edge, except that
    // <body> and tables are measured from their border edge, and a static <body> from the edge of the root element
    // (as it is placed there, unless the element is absolutely positioned and so placed against its containing block).
    auto firstBorderBox = LayoutRect { rects.isEmpty() ? FloatRect { } : rects.first() };
    if (auto geometry = boxGeometry(node); geometry && !box->isInlineBox())
        firstBorderBox = geometry->borderBox;
    metrics.offsetParent = offsetParent(*element);
    auto origin = LayoutPoint { };
    if (RefPtr parent = metrics.offsetParent) {
        CheckedPtr parentBox = m_boxForNode.get(parent.get());
        auto parentBorderBox = absoluteBorderBox(*parentBox).value_or(LayoutRect { });
        if (isBody(*parent) && positioningStyle(*parentBox).position() == PositionType::Static) {
            if (!box->isOutOfFlowPositioned()) {
                if (auto rootBorderBox = absoluteBorderBox(parentBox->parent()))
                    origin = rootBorderBox->location();
            }
        } else {
            origin = parentBorderBox.location();
            if (!isBody(*parent) && !parentBox->isTableBox()) {
                auto& parentGeometry = m_layoutState->geometryForBox(*parentBox);
                origin.move(parentGeometry.borderStart(), parentGeometry.borderBefore());
            }
        }
    }
    auto offsetLeft = firstBorderBox.x() - origin.x();
    auto offsetTop = firstBorderBox.y() - origin.y();
    // <body> has no offset (CSSOM View 7), and WebKit gives a line break none.
    if (isBody(*element) || box->isLineBreakBox()) {
        offsetLeft = { };
        offsetTop = { };
    }
    metrics.offsetLeft = offsetLeft.round();
    metrics.offsetTop = offsetTop.round();
    auto bounds = LayoutRect { metrics.boundingClientRect };
    metrics.offsetWidth = snappedSize(bounds.width(), offsetLeft);
    metrics.offsetHeight = snappedSize(bounds.height(), offsetTop);

    if (box->isInlineBox())
        return metrics;
    auto borderBox = absoluteBorderBox(*box);
    if (!borderBox)
        return metrics;
    auto& geometry = m_layoutState->geometryForBox(*box);
    auto paddingBox = LayoutRect { borderBox->x() + geometry.borderStart(), borderBox->y() + geometry.borderBefore(),
        borderBox->width() - geometry.borderStart() - geometry.borderEnd(), borderBox->height() - geometry.borderBefore() - geometry.borderAfter() };
    metrics.clientLeft = geometry.borderStart().round();
    metrics.clientTop = geometry.borderBefore().round();
    // The client size of a table is that of its wrapper box, which has no border.
    auto& clientBox = box->isTableBox() ? *borderBox : paddingBox;
    metrics.clientWidth = snappedSize(clientBox.width(), clientBox.x());
    metrics.clientHeight = snappedSize(clientBox.height(), clientBox.y());

    // Element::clientWidth and scrollWidth: the root element (<body> in quirks mode) reports the viewport, and scrolls
    // the document.
    auto isViewportElement = m_document->inQuirksMode() ? isBody(*element) : m_document->documentElement() == element;
    if (isViewportElement) {
        metrics.clientWidth = m_viewportSize.width().round();
        metrics.clientHeight = m_viewportSize.height().round();
        auto area = LayoutRect { { }, m_viewportSize };
        addScrollableOverflow(*m_initialContainingBlock, *m_initialContainingBlock, area);
        metrics.scrollWidth = area.maxX().round();
        metrics.scrollHeight = area.maxY().round();
        return metrics;
    }
    auto area = paddingBox;
    if (auto* elementBox = dynamicDowncast<ElementBox>(box.get()))
        addScrollableOverflow(*elementBox, *elementBox, area);
    metrics.scrollWidth = snappedSize(area.maxX() - paddingBox.x(), paddingBox.x());
    metrics.scrollHeight = snappedSize(area.maxY() - paddingBox.y(), paddingBox.y());
    return metrics;
}

} // namespace Layout
} // namespace WebCore
