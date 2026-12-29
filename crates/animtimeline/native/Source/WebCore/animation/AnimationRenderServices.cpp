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
#include "StyleComputedStyle+GettersInlines.h"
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

static DocumentLayoutQueries& layoutQueries(const Element& element)
{
    return DOMLayerRegistry::render().layoutQueries(protect(element.document()));
}

// The layout queries take the element they measure as the DOM members do, which are not const. They do not change it.
static Element& mutableElement(const Element& element)
{
    return const_cast<Element&>(element);
}

std::optional<LayoutSize> AnimationRenderServices::borderBoxSize(const Styleable& target) const
{
    // Neither the program nor the DOM's questions about geometry can name a pseudo-element.
    if (target.pseudoElementIdentifier)
        return std::nullopt;
    Ref element = target.element;
    if (auto* geometry = hostGeometry(element); geometry && geometry->box)
        return LayoutSize { geometry->box->size() };
    if (!isLaidOut(element))
        return std::nullopt;

    LayoutSize contentSize;
    LayoutSize logicalContentSize;
    LayoutSize logicalBorderBoxSize;
    if (!layoutQueries(element).resizeObservationSizes(element, contentSize, logicalContentSize, logicalBorderBoxSize))
        return std::nullopt;
    CheckedPtr style = element->existingComputedStyle();
    return style && !style->writingMode().isHorizontal() ? logicalBorderBoxSize.transposedSize() : logicalBorderBoxSize;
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

std::optional<AnimationScrollOffsets> AnimationRenderServices::scrollOffsets(const Element& source) const
{
    auto geometry = [&] -> std::optional<HostScrollContainer> {
        if (!isDisplayed(source))
            return std::nullopt;
        if (auto* geometry = hostGeometry(source); geometry && geometry->scrollContainer)
            return geometry->scrollContainer;
        if (!isLaidOut(source))
            return std::nullopt;
        if (source.document().scrollingElement() != &source && !isScrollContainer(source, source.existingComputedStyle()))
            return std::nullopt;
        auto& queries = layoutQueries(source);
        auto& element = mutableElement(source);
        return HostScrollContainer {
            FloatPoint(queries.scrollLeft(element), queries.scrollTop(element)),
            FloatSize(queries.clientWidth(element), queries.clientHeight(element)),
            FloatSize(queries.scrollWidth(element), queries.scrollHeight(element)),
        };
    }();
    if (!geometry)
        return std::nullopt;

    // scrollLeft and scrollTop count from where the content starts; a scroll offset counts from the left and from the top.
    auto maximumOffset = FloatPoint { (geometry->scrollSize - geometry->clientSize).expandedTo({ }) };
    auto offset = geometry->scrollPosition;
    if (CheckedPtr style = source.existingComputedStyle()) {
        if (!style->writingMode().isAnyLeftToRight())
            offset.move(maximumOffset.x(), 0);
        if (!style->writingMode().isAnyTopToBottom())
            offset.move(0, maximumOffset.y());
    }
    return AnimationScrollOffsets { offset, maximumOffset };
}

std::optional<ViewTimelineSubjectGeometry> AnimationRenderServices::viewTimelineSubjectGeometry(const Styleable& subject, bool isVertical) const
{
    RefPtr container = nearestScrollContainer(subject);
    if (!container || subject.pseudoElementIdentifier)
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

    Ref element = subject.element;
    auto box = [&] -> std::optional<FloatRect> {
        if (auto* geometry = hostGeometry(element); geometry && geometry->box)
            return geometry->box;
        auto size = borderBoxSize(subject);
        if (!size || !isLaidOut(*container))
            return std::nullopt;
        // Where the box is now without its transforms, and from that where it is when nothing is scrolled.
        auto& queries = layoutQueries(element);
        auto location = queries.localToAbsolute(element, { }, CoordinateTransforms::Ignore);
        if (container != container->document().documentElement()) {
            auto containerLocation = queries.localToAbsolute(*container, { }, CoordinateTransforms::Ignore);
            location.move(offsets->scrollOffset.x() - containerLocation.x() - queries.clientLeft(*container), offsets->scrollOffset.y() - containerLocation.y() - queries.clientTop(*container));
        }
        return FloatRect { location, FloatSize { *size } };
    }();
    if (!box)
        return std::nullopt;

    auto clientSize = [&] -> FloatSize {
        if (auto* geometry = hostGeometry(*scrollingElement); geometry && geometry->scrollContainer)
            return geometry->scrollContainer->clientSize;
        auto& queries = layoutQueries(*scrollingElement);
        return FloatSize(queries.clientWidth(*scrollingElement), queries.clientHeight(*scrollingElement));
    }();

    // No sticky positioning: it moves a box only while its container is scrolled, which is the work of whoever scrolls.
    return ViewTimelineSubjectGeometry {
        .scrollOffset = isVertical ? offsets->scrollOffset.y() : offsets->scrollOffset.x(),
        .maximumScrollOffset = isVertical ? offsets->maximumScrollOffset.y() : offsets->maximumScrollOffset.x(),
        .scrollContainerSize = isVertical ? clientSize.height() : clientSize.width(),
        .subjectOffset = isVertical ? box->y() : box->x(),
        .subjectSize = isVertical ? box->height() : box->width(),
        .scrollContainerStyle = container->existingComputedStyle(),
        .stickyConstraints = std::nullopt,
    };
}

void setAnimationRenderServices(AnimationRenderServices& services)
{
    ASSERT(!installedAnimationRenderServices || installedAnimationRenderServices == &services);
    installedAnimationRenderServices = &services;
}

} // namespace WebCore
