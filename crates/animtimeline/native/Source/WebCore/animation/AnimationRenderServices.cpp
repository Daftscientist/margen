// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "AnimationRenderServices.h"

#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "DocumentLayoutQueries.h"
#include "Element.h"
#include "ElementInlines.h"
#include "HTMLBodyElement.h"
#include "HTMLElement.h"
#include "NodeDocument.h"
#include "PseudoElement.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleEnvironment.h"
#include "Styleable.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/WeakHashMap.h>

namespace WebCore {

static AnimationRenderServices* installedAnimationRenderServices;

AnimationRenderServices& AnimationRenderServices::singleton()
{
    if (installedAnimationRenderServices)
        return *installedAnimationRenderServices;
    static NeverDestroyed<AnimationRenderServices> withoutRenderTree;
    return withoutRenderTree.get();
}

bool AnimationRenderServices::isBeingRendered(const Styleable& target) const
{
    Ref element = target.element;
    if (!element->isConnected())
        return false;
    CheckedPtr style = element->computedStyle(target.pseudoElementIdentifier);
    if (!style || style->display() == Style::DisplayType::None || style->display() == Style::DisplayType::Contents)
        return false;
    // A pseudo-element's box hangs off its element's box.
    RefPtr firstAncestor = target.pseudoElementIdentifier ? element.ptr() : element->parentElementInComposedTree();
    for (RefPtr ancestor = firstAncestor; ancestor; ancestor = ancestor->parentElementInComposedTree()) {
        CheckedPtr ancestorStyle = ancestor->computedStyle();
        if (!ancestorStyle || ancestorStyle->display() == Style::DisplayType::None)
            return false;
    }
    return true;
}

bool AnimationRenderServices::hasBox(const Styleable& target) const
{
    Ref element = target.element;
    if (!element->isConnected())
        return false;
    // Only styles that exist are read: this is asked in the middle of an update of the animations.
    CheckedPtr elementStyle = element->existingComputedStyle();
    CheckedPtr style = elementStyle && target.pseudoElementIdentifier ? elementStyle->pseudoElementStyle(*target.pseudoElementIdentifier) : elementStyle.get();
    if (style && (style->display() == Style::DisplayType::None || style->display() == Style::DisplayType::Contents))
        return false;
    RefPtr firstAncestor = target.pseudoElementIdentifier ? element.ptr() : element->parentElementInComposedTree();
    for (RefPtr ancestor = firstAncestor; ancestor; ancestor = ancestor->parentElementInComposedTree()) {
        if (CheckedPtr ancestorStyle = ancestor->existingComputedStyle(); ancestorStyle && ancestorStyle->display() == Style::DisplayType::None)
            return false;
    }
    return true;
}

// MARK: - Geometry given by the program

struct HostGeometry {
    std::optional<HostScrollContainer> scrollContainer;
    std::optional<FloatRect> box;
};

static WeakHashMap<Element, HostGeometry, WeakPtrImplWithEventTargetData>& hostGeometries()
{
    static NeverDestroyed<WeakHashMap<Element, HostGeometry, WeakPtrImplWithEventTargetData>> geometries;
    return geometries;
}

static const HostGeometry* hostGeometry(const Element& element)
{
    auto& geometries = hostGeometries();
    auto iterator = geometries.find(element);
    return iterator == geometries.end() ? nullptr : &iterator->value;
}

template<typename T> static void setHostGeometry(Element& element, std::optional<T> HostGeometry::* member, std::optional<T>&& value)
{
    auto& geometries = hostGeometries();
    auto* existing = hostGeometry(element);
    if (existing ? existing->*member == value : !value)
        return;

    auto& geometry = geometries.ensure(element, [] { return HostGeometry { }; }).iterator->value;
    geometry.*member = WTF::move(value);
    if (!geometry.scrollContainer && !geometry.box)
        geometries.remove(element);
    DocumentAnimationExtension::geometryDidChange(protect(element.document()));
}

void setHostScrollContainer(Element& element, std::optional<HostScrollContainer>&& scrollContainer)
{
    setHostGeometry(element, &HostGeometry::scrollContainer, WTF::move(scrollContainer));
}

void setHostBox(Element& element, std::optional<FloatRect>&& box)
{
    setHostGeometry(element, &HostGeometry::box, WTF::move(box));
}

// MARK: - Geometry of the document's layout

// Whether the last layout of the element's document can say where the element's box is.
static bool isLaidOut(const Element& element)
{
    return element.document().hasLivingRenderTree() && element.renderer();
}

// The element whose box the layout knows: that of the target, or the one ::before and ::after have in the tree. The other
// pseudo-elements have none, and the layout queries cannot name them.
static RefPtr<const Element> laidOutElement(const Styleable& target)
{
    RefPtr<const Element> element = [&] -> const Element* {
        if (!target.pseudoElementIdentifier)
            return &target.element;
        if (target.pseudoElementIdentifier->type == PseudoElementType::Before)
            return target.element.beforePseudoElement();
        if (target.pseudoElementIdentifier->type == PseudoElementType::After)
            return target.element.afterPseudoElement();
        return nullptr;
    }();
    return element && isLaidOut(*element) ? element : nullptr;
}

static DocumentLayoutQueries& layoutQueries(const Element& element)
{
    return DOMLayerRegistry::render().layoutQueries(protect(element.document()));
}

// The layout queries take the element they measure as the DOM members do, which are not const. They do not change it.
static Element& mutableElement(const Element& element)
{
    return const_cast<Element&>(element);
}

// The layout queries answer in CSS pixels, as the DOM members do: they divide by the zoom of the element they are asked about. The
// runtime counts in the pixels of the layout, as the lengths of a style do, so that a box and its scroll container with another
// zoom can be compared. This is the factor between the two.
static float zoomForQueries(const Element& element)
{
    Ref document = element.document();
    // These two stand for the viewport, which has the zoom of the page and not that of the element.
    if (document->documentElement() == &element || document->scrollingElement() == &element) {
        if (auto* environment = document->styleEnvironment())
            return environment->pageZoomFactor() * environment->frameScaleFactor();
        return 1;
    }
    return layoutQueries(element).usedZoom(element);
}

// The border box of an element that is laid out. Only a box has one: the renderer of an inline element or of an SVG shape is none.
static std::optional<LayoutSize> laidOutBorderBoxSize(const Element& laidOut)
{
    auto& queries = layoutQueries(laidOut);
    if (!queries.contentBoxWidth(laidOut))
        return std::nullopt;

    LayoutSize contentSize;
    LayoutSize logicalContentSize;
    LayoutSize logicalBorderBoxSize;
    if (!queries.resizeObservationSizes(mutableElement(laidOut), contentSize, logicalContentSize, logicalBorderBoxSize))
        return std::nullopt;
    logicalBorderBoxSize.scale(queries.usedZoom(laidOut));
    CheckedPtr style = laidOut.existingComputedStyle();
    return style && !style->writingMode().isHorizontal() ? logicalBorderBoxSize.transposedSize() : logicalBorderBoxSize;
}

std::optional<LayoutSize> AnimationRenderServices::borderBoxSize(const Styleable& target) const
{
    // The program cannot name a pseudo-element.
    if (auto* geometry = hostGeometry(target.element); geometry && geometry->box && !target.pseudoElementIdentifier)
        return LayoutSize { geometry->box->size() };
    if (RefPtr laidOut = laidOutElement(target))
        return laidOutBorderBoxSize(*laidOut);
    return std::nullopt;
}

std::optional<TransformOperationData> AnimationRenderServices::transformOperationData(const Styleable& target) const
{
    if (auto size = borderBoxSize(target))
        return TransformOperationData { FloatRect { { }, FloatSize { *size } } };
    return std::nullopt;
}

// Whether the element has a box, as far as the styles that are known say. An element in a display: none subtree has none.
static bool isDisplayed(const Element& target)
{
    for (RefPtr element = &target; element; element = element->parentElementInComposedTree()) {
        if (CheckedPtr style = element->existingComputedStyle(); style && style->display() == Style::DisplayType::None)
            return false;
    }
    return true;
}

// Whether the box is a scroll container, in one axis or in both. The overflow of the document element, or else of the body, is the viewport's.
static bool isScrollContainer(const Element& element, const Style::ComputedStyle* style)
{
    if (auto* geometry = hostGeometry(element); geometry && geometry->scrollContainer)
        return true;
    auto scrolls = [](Overflow overflow) {
        return overflow == Overflow::Hidden || overflow == Overflow::Scroll || overflow == Overflow::Auto;
    };
    if (!style || !(scrolls(style->overflowX()) || scrolls(style->overflowY())))
        return false;
    Ref document = element.document();
    if (document->documentElement() == &element)
        return true;
    if (document->body() != &element)
        return true;
    RefPtr documentElement = document->documentElement();
    CheckedPtr documentElementStyle = documentElement ? documentElement->existingComputedStyle() : nullptr;
    return documentElementStyle && !documentElementStyle->isOverflowVisible();
}

RefPtr<Element> AnimationRenderServices::nearestScrollContainer(const Styleable& target) const
{
    // https://drafts.csswg.org/css-overflow-3/#nearest-scrollport
    // The nearest box on the chain of containing blocks that is a scroll container, which ends at the viewport.
    Ref element = target.element;
    if (!element->isConnected() || !isDisplayed(element))
        return nullptr;

    auto positionOf = [](const Style::ComputedStyle* style) {
        return style ? style->position() : PositionType::Static;
    };

    CheckedPtr elementStyle = element->existingComputedStyle();
    CheckedPtr targetStyle = elementStyle && target.pseudoElementIdentifier ? elementStyle->pseudoElementStyle(*target.pseudoElementIdentifier) : elementStyle.get();
    auto position = positionOf(targetStyle.get());
    RefPtr documentElement = element->document().documentElement();
    for (RefPtr ancestor = target.pseudoElementIdentifier ? element.ptr() : element->parentElementInComposedTree(); ancestor && ancestor != documentElement; ancestor = ancestor->parentElementInComposedTree()) {
        CheckedPtr style = ancestor->existingComputedStyle();
        if (style && style->display() == Style::DisplayType::Contents)
            continue;
        // A box out of the flow skips the ancestors that do not contain it.
        bool containsEverything = style && (style->hasTransformRelatedProperty() || !style->filter().isNone() || style->usedContain().containsAny({ Style::ContainValue::Layout, Style::ContainValue::Paint }));
        if (position == PositionType::Fixed && !containsEverything)
            continue;
        if (position == PositionType::Absolute && !containsEverything && positionOf(style.get()) == PositionType::Static)
            continue;
        if (isScrollContainer(*ancestor, style.get()))
            return ancestor;
        position = positionOf(style.get());
    }
    return documentElement;
}

// How far the layout has scrolled an element, which may be one that cannot scroll.
static HostScrollContainer laidOutScrollContainer(const Element& laidOut)
{
    auto& queries = layoutQueries(laidOut);
    auto& element = mutableElement(laidOut);
    auto zoom = zoomForQueries(laidOut);
    return {
        FloatPoint(queries.scrollLeft(element), queries.scrollTop(element)).scaled(zoom),
        FloatSize(queries.clientWidth(element), queries.clientHeight(element)).scaled(zoom),
        FloatSize(queries.scrollWidth(element), queries.scrollHeight(element)).scaled(zoom),
    };
}

// scrollLeft and scrollTop count from where the content starts; a scroll offset counts from the left and from the top.
static AnimationScrollOffsets toScrollOffsets(const Element& source, const HostScrollContainer& geometry)
{
    auto maximumOffset = FloatPoint { (geometry.scrollSize - geometry.clientSize).expandedTo({ }) };
    auto offset = geometry.scrollPosition;
    if (CheckedPtr style = source.existingComputedStyle()) {
        if (!style->writingMode().isAnyLeftToRight())
            offset.move(maximumOffset.x(), 0);
        if (!style->writingMode().isAnyTopToBottom())
            offset.move(0, maximumOffset.y());
    }
    return { offset, maximumOffset };
}

std::optional<AnimationScrollOffsets> AnimationRenderServices::scrollOffsets(const Element& source) const
{
    if (!isDisplayed(source))
        return std::nullopt;
    if (auto* geometry = hostGeometry(source); geometry && geometry->scrollContainer)
        return toScrollOffsets(source, *geometry->scrollContainer);
    if (!isLaidOut(source))
        return std::nullopt;
    if (source.document().scrollingElement() != &source && !isScrollContainer(source, source.existingComputedStyle()))
        return std::nullopt;
    return toScrollOffsets(source, laidOutScrollContainer(source));
}

std::optional<ViewTimelineSubjectGeometry> AnimationRenderServices::viewTimelineSubjectGeometry(const Styleable& subject, bool isVertical) const
{
    RefPtr container = nearestScrollContainer(subject);
    if (!container)
        return std::nullopt;

    // The document element stands for the viewport, which the scrolling element (the body of a page in quirks mode) scrolls.
    RefPtr scrollingElement = container;
    if (container == container->document().documentElement())
        scrollingElement = container->document().scrollingElement();
    if (!scrollingElement)
        return std::nullopt;
    auto offsets = scrollOffsets(*scrollingElement);
    if (!offsets)
        return std::nullopt;

    // Timelines count from where the subject would be if nothing stuck, and add how far it can stick themselves. The program gives a
    // box like that, so there is nothing to add to it.
    std::optional<AnimationStickyConstraints> stickyConstraints;

    auto box = [&] -> std::optional<FloatRect> {
        if (auto* geometry = hostGeometry(subject.element); geometry && geometry->box && !subject.pseudoElementIdentifier)
            return geometry->box;
        RefPtr laidOut = laidOutElement(subject);
        if (!laidOut || !isLaidOut(*container))
            return std::nullopt;
        // Where the box is now without its transforms, and from that where it is when nothing is scrolled. What moves the box is how
        // far the layout has scrolled, also when the program says that it scrolls the container itself.
        auto& queries = layoutQueries(*laidOut);
        // An inline element and an SVG shape have no border box, only the rectangle around what they draw.
        FloatRect box = queries.absoluteBoundingBoxRect(*laidOut);
        if (auto size = laidOutBorderBoxSize(*laidOut))
            box = { queries.localToAbsolute(*laidOut, { }, CoordinateTransforms::Ignore), FloatSize { *size } };
        bool containerIsViewport = container == container->document().documentElement();
        if (auto sticky = queries.stickyPosition(*laidOut, containerIsViewport ? nullptr : container.get())) {
            box.move(-sticky->offset);
            stickyConstraints = AnimationStickyConstraints {
                .anchorsTop = sticky->anchorsTop,
                .anchorsBottom = sticky->anchorsBottom,
                .anchorsLeft = sticky->anchorsLeft,
                .anchorsRight = sticky->anchorsRight,
                .containingBlockRect = sticky->containingBlockRect,
                .stickyBoxRect = sticky->stickyBoxRect,
                .topOffset = sticky->topOffset,
                .bottomOffset = sticky->bottomOffset,
                .leftOffset = sticky->leftOffset,
                .rightOffset = sticky->rightOffset,
            };
        }
        if (!containerIsViewport) {
            auto scrolled = toScrollOffsets(*container, laidOutScrollContainer(*container)).scrollOffset;
            auto containerLocation = queries.localToAbsolute(*container, { }, CoordinateTransforms::Ignore);
            auto zoom = zoomForQueries(*container);
            box.move(scrolled.x() - containerLocation.x() - queries.clientLeft(*container) * zoom, scrolled.y() - containerLocation.y() - queries.clientTop(*container) * zoom);
        }
        return box;
    }();
    if (!box)
        return std::nullopt;

    auto clientSize = [&] -> FloatSize {
        if (auto* geometry = hostGeometry(*scrollingElement); geometry && geometry->scrollContainer)
            return geometry->scrollContainer->clientSize;
        return laidOutScrollContainer(*scrollingElement).clientSize;
    }();

    return ViewTimelineSubjectGeometry {
        .scrollOffset = isVertical ? offsets->scrollOffset.y() : offsets->scrollOffset.x(),
        .maximumScrollOffset = isVertical ? offsets->maximumScrollOffset.y() : offsets->maximumScrollOffset.x(),
        .scrollContainerSize = isVertical ? clientSize.height() : clientSize.width(),
        .subjectOffset = isVertical ? box->y() : box->x(),
        .subjectSize = isVertical ? box->height() : box->width(),
        .scrollContainerStyle = container->existingComputedStyle(),
        .stickyConstraints = stickyConstraints,
    };
}

void setAnimationRenderServices(AnimationRenderServices& services)
{
    ASSERT(!installedAnimationRenderServices || installedAnimationRenderServices == &services);
    installedAnimationRenderServices = &services;
}

} // namespace WebCore
