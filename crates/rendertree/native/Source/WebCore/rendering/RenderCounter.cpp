/*
 * Copyright (C) 2004 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"
#include "RenderCounter.h"

#include "CSSCounterStyleRegistry.h"
#include "CounterDirectives.h"
#include "CounterNode.h"
#include "Document.h"
#include "ContainerNodeInlines.h"
#include "ElementInlines.h"
#include "HTMLNames.h"
#include "HTMLOListElement.h"
#include "NodeRendererInlines.h"
#include "RenderChildIterator.h"
#include "RenderDescendantIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include "RenderListItem.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleComputedStyle.h"
#include "StyleCounterReset.h"
#include <wtf/SaturatingArithmetic.h>
#include <wtf/SetForScope.h>
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>

#if ENABLE(TREE_DEBUGGING)
#include <stdio.h>
#endif

namespace WebCore {

using namespace HTMLNames;

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderCounter);

using CounterMap = HashMap<AtomString, Ref<CounterNode>>;
using CounterMaps = SingleThreadWeakHashMap<RenderElement, std::unique_ptr<CounterMap>>;

static CounterNode* makeCounterNode(RenderElement&, const AtomString& identifier, bool alwaysCreateCounter);

static CounterMaps& NODELETE counterMaps()
{
    static NeverDestroyed<CounterMaps> staticCounterMaps;
    return staticCounterMaps;
}

// What an update of a render tree has to know about its counters. A tree gets one with its first counter node, so a document
// whose counters nobody reads has none.
struct CountersOfView {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(CountersOfView);

    // The names that have nodes. Nobody has asked for the others yet.
    HashSet<AtomString> identifiers;
    // Renderers that may count and have no node for it: new ones, and ones whose node went away with the scope it was in.
    SingleThreadWeakHashSet<RenderElement> renderersNeedingNodes;
    // The nodes of reversed counters whose start is calculated, with the counter's name.
    SingleThreadWeakHashMap<CounterNode, AtomString> calculatedStarts;
};

using CountersOfViews = SingleThreadWeakHashMap<RenderView, std::unique_ptr<CountersOfView>>;

static CountersOfViews& NODELETE countersOfViews()
{
    static NeverDestroyed<CountersOfViews> staticCountersOfViews;
    return staticCountersOfViews;
}

static CountersOfView* countersOfViewIfExists(const RenderView& view)
{
    auto iterator = countersOfViews().find(view);
    return iterator == countersOfViews().end() ? nullptr : iterator->value.get();
}

static const AtomString& listItemIdentifier()
{
    static NeverDestroyed<AtomString> identifier { "list-item"_s };
    return identifier.get();
}

// Descend into a subtree to find its last RenderElement in pre-order, stopping at style containment boundaries.
static RenderElement* lastDescendantRespectingContainment(RenderElement& start)
{
    auto* current = &start;
    while (!current->shouldApplyStyleContainment()) {
        auto* lastChild = childrenOfType<RenderElement>(*current).last();
        if (!lastChild)
            break;
        current = lastChild;
    }
    return current;
}

// This function processes the renderer tree in pre-order, returning the previous
// renderer while respecting contain:style boundaries.
static RenderElement* previousInPreOrderRespectingContainment(const RenderElement& renderer)
{
    auto* previous = renderer.previousSibling();
    while (previous) {
        if (auto* previousElement = dynamicDowncast<RenderElement>(previous))
            return lastDescendantRespectingContainment(*previousElement);
        previous = previous->previousSibling();
    }
    auto* parent = renderer.parent();
    if (parent && parent->shouldApplyStyleContainment())
        return nullptr;
    return parent;
}

// Unwrap anonymous block to find the last real element it contains. It has none when all of its content is text.
static RenderElement* lastDescendantInAnonymousBlock(RenderElement& anonymousBlock)
{
    ASSERT(anonymousBlock.isAnonymous());
    for (auto* child = anonymousBlock.lastChild(); child; child = child->previousSibling()) {
        auto* element = dynamicDowncast<RenderElement>(*child);
        if (!element)
            continue;
        if (!element->isAnonymous())
            return element;
        if (auto* descendant = lastDescendantInAnonymousBlock(*element))
            return descendant;
    }
    return nullptr;
}

static RenderElement* previousSiblingUnwrappingAnonymous(const RenderElement& renderer)
{
    for (auto* previous = renderer.previousSibling(); previous; previous = previous->previousSibling()) {
        auto* previousElement = dynamicDowncast<RenderElement>(previous);
        if (!previousElement)
            continue;
        if (!previousElement->isAnonymous())
            return previousElement;
        // Text alone in an anonymous block does not separate the elements around it.
        if (auto* descendant = lastDescendantInAnonymousBlock(*previousElement))
            return descendant;
    }
    return nullptr;
}

static RenderElement* previousSiblingOrParentSkippingAnonymous(const RenderElement& renderer)
{
    for (auto* parent = renderer.parent(); parent; parent = parent->parent()) {
        if (!parent->isAnonymous()) {
            if (parent->shouldApplyStyleContainment())
                return nullptr;
            return parent;
        }
        if (auto* previous = previousSiblingUnwrappingAnonymous(*parent))
            return previous;
    }
    return nullptr;
}

static RenderElement* previousSiblingOrParent(const RenderElement& renderer)
{
    if (auto* previous = previousSiblingUnwrappingAnonymous(renderer))
        return previous;

    return previousSiblingOrParentSkippingAnonymous(renderer);
}

static inline bool NODELETE areRenderersElementsSiblings(const RenderElement& first, const RenderElement& second)
{
    return first.firstNonAnonymousAncestor() == second.firstNonAnonymousAncestor();
}

static RenderElement* nextInPreOrder(const RenderElement& renderer, const RenderElement* stayWithin, bool skipDescendants = false)
{
    auto* next = skipDescendants
        ? renderer.nextInPreOrderAfterChildren(stayWithin)
        : renderer.nextInPreOrder(stayWithin);
    for (; next; next = next->nextInPreOrder(stayWithin)) {
        if (auto* nextElement = dynamicDowncast<RenderElement>(next))
            return nextElement;
    }
    return nullptr;
}

// The generation of the counter scopes: it changes whenever a renderer that can take part in a counter's scope was
// added, removed or restyled, and a reversed counter that has to calculate its start calculates it again for
// a new generation. 0 is the generation of no calculation.
static unsigned s_scopeGeneration = 1;

void RenderCounter::noteScopeChanged()
{
    ++s_scopeGeneration;
}

unsigned RenderCounter::scopeGeneration()
{
    return s_scopeGeneration;
}

// What a list element (ol, ul) does to the list-item counter when the style sheets do not: the user agent style
// sheet and the start and reversed attributes of ol. Author style replaces it with a counter-reset of its own.
static bool isListContainer(const RenderElement& renderer)
{
    RefPtr element = renderer.element();
    return element && isHTMLListElement(*element);
}

// A list written directly inside another list (not inside one of its items), as in <ol><ol>...</ol><li>...</ol>:
// the items that follow it belong to the outer list, and the inner list counts only its own items.
static bool isListDirectlyInList(const RenderElement& renderer, const AtomString& identifier)
{
    if (identifier != "list-item"_s || !isListContainer(renderer))
        return false;
    auto* parent = renderer.firstNonAnonymousAncestor();
    return parent && isListContainer(*parent);
}

// Whether the renderer may do something to a counter: by its style, or to list-item as a list or an item.
static bool mayCount(const RenderElement& renderer)
{
    return !renderer.style().usedCounterDirectives().map.isEmpty() || is<RenderListItem>(renderer) || isListContainer(renderer);
}

struct ListElementReset {
    std::optional<int> value;
    bool isReversed { false };
};

static std::optional<ListElementReset> listElementReset(const RenderElement& renderer)
{
    RefPtr element = renderer.element();
    if (!element)
        return std::nullopt;
    if (RefPtr list = dynamicDowncast<HTMLOListElement>(*element)) {
        if (!list->isReversed())
            return ListElementReset { saturatingSum<int>(list->start(), -1), false };
        // The first item of a reversed list that has a start shows it: its automatic increment is -1.
        // Without a start, the start is calculated from the items.
        if (list->hasExplicitStart())
            return ListElementReset { saturatingSum<int>(list->start(), 1), true };
        return ListElementReset { std::nullopt, true };
    }
    if (isHTMLListElement(*element))
        return ListElementReset { 0, false };
    return std::nullopt;
}

// How the used counter-reset treats a counter on a style: 0 not at all, or as not reversed, 1 reversed with an integer,
// 2 reversed without one (its start is calculated). The directives hold the integer, and do not tell these apart.
static unsigned reversalOfCounterReset(const Style::ComputedStyle& style, const AtomString& identifier)
{
    unsigned result = 0;
    for (auto& item : style.counterReset()) {
        if (item.name.value != identifier)
            continue;
        result = !item.isReversed ? 0 : (item.value ? 1 : 2);
    }
    return result;
}

static std::optional<CounterPlan> planCounter(RenderElement& renderer, const AtomString& identifier)
{
    // We must have a generating node or else we cannot have a counter.
    RefPtr generatingElement = renderer.generatingElement();
    if (!generatingElement)
        return std::nullopt;

    auto& style = renderer.style();
    if (!style.pseudoElementType()) {
        // Sometimes elements have more than one renderer. Only the first one gets the counter
        // LayoutTests/http/tests/css/counter-crash.html
        if (generatingElement->renderer() != &renderer)
            return std::nullopt;
    }

    auto directives = style.usedCounterDirectives().map.get(identifier);

    CounterPlan plan;
    plan.hasDirective = true;
    bool hasReset = directives.resetValue.has_value();
    int resetValue = directives.resetValue.value_or(0);
    if (hasReset) {
        auto reversal = reversalOfCounterReset(style, identifier);
        plan.isReversed = reversal != 0;
        plan.startIsCalculated = reversal == 2;
    }

    std::optional<int> incrementValue = directives.incrementValue;
    if (identifier == "list-item"_s) {
        if (!hasReset && style.counterReset().isNone()) {
            if (auto listReset = listElementReset(renderer)) {
                hasReset = true;
                resetValue = listReset->value.value_or(0);
                plan.isReversed = listReset->isReversed;
                plan.startIsCalculated = !listReset->value;
            }
        }
        if (!incrementValue && is<RenderListItem>(renderer)) {
            // A list item adds 1 to list-item, or -1 when the counter is reversed, unless counter-increment names it
            // (CSS Lists 3, "The Implicit list-item Counter"). A counter that the item itself resets is known to be
            // reversed or not; otherwise the counter the item is in the scope of decides, when the node is placed.
            if (hasReset)
                incrementValue = plan.isReversed ? -1 : 1;
            else {
                incrementValue = 1;
                plan.incrementIsAutomatic = true;
            }
        }
    }

    // The type of a node that only increments is the empty set of flags: Increment is the first, zero valued enumerator.
    if (!directives.setValue && !hasReset && !incrementValue)
        return std::nullopt;
    if (directives.setValue)
        plan.type.add(CounterNode::Type::Set);
    if (hasReset)
        plan.type.add(CounterNode::Type::Reset);

    plan.increment = incrementValue.value_or(0);
    plan.set = directives.setValue;
    if (directives.setValue)
        plan.value = *directives.setValue;
    else if (hasReset)
        plan.value = saturatingSum<int>(resetValue, plan.increment);
    else
        plan.value = plan.increment;
    return plan;
}

// - Finds the insertion point for the counter described by counterOwner, isReset and
// identifier in the CounterNode tree for identifier and sets parent and
// previousSibling accordingly.
// - The function returns true if the counter whose insertion point is searched is NOT
// the root of the tree.
// - The root of the tree is a counter reference that is not in the scope of any other
// counter with the same identifier.
// - All the counter references with the same identifier as this one that are in
// children or subsequent siblings of the renderer that owns the root of the tree
// form the rest of the nodes of the tree.
// - The root of the tree is always a reset type reference.
// - A subtree rooted at any reset node in the tree is equivalent to all counter
// references that are in the scope of the counter or nested counter defined by that
// reset node.
// - Non-reset CounterNodes cannot have descendants.

struct CounterInsertionPoint {
    RefPtr<CounterNode> parent;
    RefPtr<CounterNode> previousSibling;
};

static CounterInsertionPoint findPlaceForCounter(RenderElement& counterOwner, const AtomString& identifier, OptionSet<CounterNode::Type> type)
{
    // We cannot stop searching for counters with the same identifier before we also
    // check this renderer, because it may affect the positioning in the tree of our counter.
    auto* searchEndRenderer = previousSiblingOrParent(counterOwner);
    // We check renderers in preOrder from the renderer that our counter is attached to
    // towards the beginning of the document for counters with the same identifier as the one
    // we are trying to find a place for. This is the next renderer to be checked.
    auto* currentRenderer = previousInPreOrderRespectingContainment(counterOwner);
    RefPtr<CounterNode> previousSibling;

    // Establish counter nodes previous to currentRenderer in order that calling
    // makeCounterNode on currentRenderer does not recurse into this function.
    if (currentRenderer && !currentRenderer->hasCounterNodeMap()) {
        Vector<RenderElement*> previousRenderers;
        RenderElement* current = currentRenderer;
        while (current && !current->hasCounterNodeMap()) {
            if (!current->style().usedCounterDirectives().map.isEmpty())
                previousRenderers.append(current);
            current = previousInPreOrderRespectingContainment(*current);
        }
        while (!previousRenderers.isEmpty())
            makeCounterNode(*previousRenderers.takeLast(), identifier, false);
    }

    bool isReset = type.contains(CounterNode::Type::Reset);
    while (currentRenderer) {
        RefPtr currentCounter = makeCounterNode(*currentRenderer, identifier, false);
        if (searchEndRenderer == currentRenderer) {
            // We may be at the end of our search.
            if (currentCounter) {
                // We have a suitable counter on the EndSearchRenderer.
                if (previousSibling) {
                    // But we already found another counter that we come after.
                    if (currentCounter->actsAsReset()) {
                        // We found a reset counter that is on a renderer that is a sibling of ours or a parent.
                        if (isReset && areRenderersElementsSiblings(*currentRenderer, counterOwner)) {
                            // We are also a reset counter and the previous reset was on a sibling renderer
                            // hence we are the next sibling of that counter if that reset is not a root or
                            // we are a root node if that reset is a root.
                            auto* parent = currentCounter->parent();
                            return { parent, parent ? currentCounter : nullptr };
                        }
                        // We are not a reset node or the previous reset must be on an ancestor of our owner renderer
                        // hence we must be a child of that reset counter.
                        // In some cases renderers can be reparented (ex. nodes inside a table but not in a column or row).
                        // In these cases the identified previousSibling will be invalid as its parent is different from
                        // our identified parent.
                        if (previousSibling->parent() != currentCounter)
                            previousSibling = nullptr;
                        return { currentCounter, WTF::move(previousSibling) };
                    }
                    // CurrentCounter, the counter at the EndSearchRenderer, is not reset.
                    if (!isReset || !areRenderersElementsSiblings(*currentRenderer, counterOwner)) {
                        // If the node we are placing is not reset or we have found a counter that is attached
                        // to an ancestor of the placed counter's owner renderer we know we are a sibling of that node.
                        if (currentCounter->parent() != previousSibling->parent())
                            return { };
                        return { currentCounter->parent(), WTF::move(previousSibling) };
                    }
                } else { 
                    // We are at the potential end of the search, but we had no previous sibling candidate
                    // In this case we follow pretty much the same logic as above but no ASSERTs about 
                    // previousSibling, and when we are a sibling of the end counter we must set previousSibling
                    // to currentCounter.
                    if (currentCounter->actsAsReset()) {
                        if (isReset && areRenderersElementsSiblings(*currentRenderer, counterOwner))
                            return { currentCounter->parent(), currentCounter };
                        return { currentCounter, WTF::move(previousSibling) };
                    }
                    if (!isReset || !areRenderersElementsSiblings(*currentRenderer, counterOwner))
                        return { currentCounter->parent(), currentCounter };
                    previousSibling = currentCounter;
                }
            }
            // We come here if the previous sibling or parent of our owner renderer had no
            // good counter, or we are a reset node and the counter on the previous sibling
            // of our owner renderer was not a reset counter.
            // Set a new goal for the end of the search.
            searchEndRenderer = previousSiblingOrParent(*currentRenderer);
        } else {
            // We are searching descendants of a previous sibling of the renderer that the
            // counter being placed is attached to.
            if (currentCounter) {
                // We found a suitable counter.
                if (previousSibling) {
                    // Since we had a suitable previous counter before, we should only consider this one as our 
                    // previousSibling if it is a reset counter and hence the current previousSibling is its child.
                    if (currentCounter->actsAsReset()) {
                        // Two elements beside each other that both reset the counter are siblings: the later one stays.
                        if (!previousSibling->parent() || previousSibling->parent() != currentCounter->parent())
                            previousSibling = currentCounter;
                        // We are no longer interested in previous siblings of the currentRenderer or their children
                        // as counters they may have attached cannot be the previous sibling of the counter we are placing.
                        currentRenderer = currentRenderer->firstNonAnonymousAncestor();
                        continue;
                    }
                } else
                    previousSibling = currentCounter;
                currentRenderer = previousSiblingOrParent(*currentRenderer);
                continue;
            }
        }
        // This function is designed so that the same test is not done twice in an iteration, except for this one
        // which may be done twice in some cases. Rearranging the decision points though, to accommodate this
        // performance improvement would create more code duplication than is worthwhile in my opinion and may further
        // impede the readability of this already complex algorithm.
        if (previousSibling)
            currentRenderer = previousSiblingOrParent(*currentRenderer);
        else
            currentRenderer = previousInPreOrderRespectingContainment(*currentRenderer);
    }
    return { };
}

// The starting value of a reversed counter that counter-reset gives no integer, which the specification calculates
// when the counter is used (CSS Lists 3, "Instantiating Counters"): the counter counts down by what the elements
// in its scope increment it by, so it has to start at the sum of those, plus the last non-zero one, which makes the
// last element show the size of its own step (a list of three items shows 3, 2, 1). A counter-set in the scope
// ends the sum, as the value is known from there on.
//
// The scope is what follows the counter's owner: the owner, its descendants, and its following siblings with their
// descendants, up to a sibling that resets the counter again, and leaving out what a counter nested in the scope
// takes over. The calculation reads the used styles of the renderers, not the counter tree, whose nodes are made
// one at a time as counters are used and so do not all exist yet.
static int calculatedStartOfReversedCounter(RenderElement& owner, const AtomString& identifier)
{
    int total = 0;
    int lastNonZeroDecrement = 0;
    bool valueIsKnown = false;

    auto add = [&](const CounterPlan& plan) {
        // The counter is reversed, so the list item's automatic increment is -1.
        int decrement = plan.incrementIsAutomatic ? 1 : saturatingDifference<int>(0, plan.increment);
        if (decrement)
            lastNonZeroDecrement = decrement;
        if (plan.set) {
            total = saturatingSum<int>(total, *plan.set);
            valueIsKnown = true;
            return;
        }
        total = saturatingSum<int>(total, decrement);
    };

    if (auto ownPlan = planCounter(owner, identifier))
        add(*ownPlan);

    const RenderElement* stayWithin = isListDirectlyInList(owner, identifier) ? &owner : owner.firstNonAnonymousAncestor();
    RenderElement* current = &owner;
    bool skipDescendants = owner.shouldApplyStyleContainment();
    while (!valueIsKnown && (current = nextInPreOrder(*current, stayWithin, skipDescendants))) {
        skipDescendants = current->shouldApplyStyleContainment();
        auto plan = planCounter(*current, identifier);
        if (!plan)
            continue;
        if (plan->type.contains(CounterNode::Type::Reset)) {
            // A sibling that resets the counter again replaces it, and takes over from there.
            if (areRenderersElementsSiblings(*current, owner))
                break;
            // A counter nested in the scope has the element, its siblings and their descendants in its own scope,
            // that is, everything up to the end of its parent. Continue after that. A nested list element only
            // takes its own items: what follows it in the parent still counts for the list around it.
            if (isListDirectlyInList(*current, identifier)) {
                skipDescendants = true;
                continue;
            }
            current = current->firstNonAnonymousAncestor();
            skipDescendants = true;
            continue;
        }
        add(*plan);
    }
    return saturatingSum<int>(total, lastNonZeroDecrement);
}

// Gives every reversed counter that the node is in the scope of, and that has no start yet, its start.
static void calculateStartsOfReversedCounters(CounterNode& node, const AtomString& identifier)
{
    for (RefPtr current = &node; current; current = current->parent()) {
        if (!current->startIsCalculated() || current->calculatedStartGeneration() == s_scopeGeneration)
            continue;
        current->setCalculatedStart(calculatedStartOfReversedCounter(current->owner(), identifier), s_scopeGeneration);
    }
}

static bool isBelow(CounterNode& node, CounterNode& ancestor)
{
    RefPtr current = node.parent();
    while (current && current != &ancestor)
        current = current->parent();
    return current;
}

static CounterNode* makeCounterNode(RenderElement& renderer, const AtomString& identifier, bool alwaysCreateCounter)
{
    if (renderer.hasCounterNodeMap()) {
        ASSERT(counterMaps().contains(renderer));
        if (auto* node = counterMaps().find(renderer)->value->get(identifier))
            return node;
    }

    auto plan = planCounter(renderer, identifier);
    if (!plan && !alwaysCreateCounter)
        return nullptr;

    auto& maps = counterMaps();

    auto type = plan ? plan->type : OptionSet<CounterNode::Type> { };
    auto newNode = CounterNode::create(renderer, plan ? *plan : CounterPlan { });

    auto place = findPlaceForCounter(renderer, identifier, type);
    if (place.parent)
        protect(place.parent)->insertAfter(newNode, place.previousSibling.get(), identifier);

    maps.add(renderer, makeUnique<CounterMap>()).iterator->value->add(identifier, newNode.copyRef());
    renderer.setHasCounterNodeMap(true);

    auto& countersOfView = *countersOfViews().ensure(renderer.view(), [] {
        return makeUnique<CountersOfView>();
    }).iterator->value;
    countersOfView.identifiers.add(identifier);
    if (newNode->startIsCalculated())
        countersOfView.calculatedStarts.add(newNode.get(), AtomString { identifier });

    bool beginsScope = newNode->hasResetType();
    if (newNode->parent() && !beginsScope)
        return newNode.unsafePtr();

    // Check if some nodes that were previously root nodes should become children of this node now, and if a new scope takes nodes
    // from the scope before it.
    auto* currentRenderer = &renderer;
    auto* stayWithin = renderer.firstNonAnonymousAncestor();
    bool skipDescendants = renderer.shouldApplyStyleContainment();
    while ((currentRenderer = nextInPreOrder(*currentRenderer, stayWithin, skipDescendants))) {
        skipDescendants = currentRenderer->shouldApplyStyleContainment();
        bool isBesideRenderer = stayWithin == currentRenderer->firstNonAnonymousAncestor();
        RefPtr currentCounter = currentRenderer->hasCounterNodeMap() ? maps.find(*currentRenderer)->value->get(identifier) : nullptr;
        if (!currentCounter) {
            // A scope beside this one ends it, also when its own node is still to be made.
            if (isBesideRenderer) {
                if (auto currentPlan = planCounter(*currentRenderer, identifier); currentPlan && currentPlan->type.contains(CounterNode::Type::Reset))
                    break;
            }
            continue;
        }
        bool isReset = currentCounter->hasResetType();
        if (isBesideRenderer && isReset) {
            // It is made again when its place is not beside this node any more.
            if (currentCounter->parent() && currentCounter->parent() != newNode->parent())
                RenderCounter::destroyCounterNode(*currentRenderer, identifier);
            break;
        }
        skipDescendants = true;
        if (!currentCounter->parent()) {
            newNode->insertAfter(*currentCounter, protect(newNode->lastChild()), identifier);
            continue;
        }
        if (!beginsScope || isBelow(*currentCounter, newNode))
            continue;
        // The node is in a scope that ends here. It is made again in the scope it is in now.
        RenderCounter::destroyCounterNode(*currentRenderer, identifier);
        // What is below a reset went away with it. Below another node there can be more nodes of the same scope.
        skipDescendants = isReset || currentRenderer->shouldApplyStyleContainment();
    }

    return newNode.unsafePtr();
}

RenderCounter::RenderCounter(Document& document, const Style::Content::Counter& counter)
    : RenderText(Type::Counter, document, emptyString())
    , m_counter(counter)
{
    ASSERT(isRenderCounter());
    view().addCounterNeedingUpdate(*this);
}

// Do not add any code in below destructor. Add it to willBeDestroyed() instead.
RenderCounter::~RenderCounter() = default;

void RenderCounter::willBeDestroyed()
{
    if (m_counterNode) {
        m_counterNode->removeRenderer(*this);
        ASSERT(!m_counterNode);
    }
    
    RenderText::willBeDestroyed();
}

ASCIILiteral RenderCounter::renderName() const
{
    return "RenderCounter"_s;
}

// Whether something counted before this node, or at it, in its counter tree. If not, the counter is only used so far.
static bool isInstantiated(const CounterNode& counterNode)
{
    for (RefPtr node = &counterNode; node; node = node->parent()) {
        for (RefPtr current = node; current; current = current->previousSibling()) {
            if (current->hasDirective())
                return true;
        }
    }
    return false;
}

// The root of a counter tree inside an element with style containment does not have the counter around the element as its
// parent, because nothing inside the element may change that counter. The counter around it is still in scope there: it is
// the counter's value where nothing inside the element has counted yet, and the outer level of counters().
// https://drafts.csswg.org/css-contain-2/#containment-style
static CounterNode* enclosingCounterNode(CounterNode& root, const AtomString& identifier)
{
    ASSERT(!root.parent());
    for (auto* ancestor = root.owner().parent(); ancestor; ancestor = ancestor->parent()) {
        if (!ancestor->shouldApplyStyleContainment())
            continue;
        auto* counterNode = makeCounterNode(*ancestor, identifier, true);
        if (isInstantiated(*counterNode)) {
            calculateStartsOfReversedCounters(*counterNode, identifier);
            return counterNode;
        }
    }
    return nullptr;
}

String RenderCounter::textForNode(CounterNode& node) const
{
    auto& identifier = m_counter.identifier.value;
    RefPtr counterNode = &node;
    if (!isInstantiated(node)) {
        RefPtr root = &node;
        while (RefPtr parent = root->parent())
            root = parent;
        if (RefPtr enclosingNode = enclosingCounterNode(*root, identifier))
            return textForNode(*enclosingNode);
    }

    int value = counterNode->actsAsReset() ? counterNode->value() : counterNode->countInParent();

    auto counterText = [&](int value) {
        return counterStyle()->text(value, writingMode());
    };
    auto text = counterText(value);
    if (!m_counter.separator.value.isNull()) {
        if (!counterNode->actsAsReset())
            counterNode = counterNode->parent();
        while (RefPtr parent = counterNode->parent()) {
            text = makeString(counterText(counterNode->countInParent()), m_counter.separator.value, text);
            counterNode = parent;
        }
        if (RefPtr enclosingNode = enclosingCounterNode(*counterNode, identifier))
            text = makeString(textForNode(*enclosingNode), m_counter.separator.value, text);
    }

    return text;
}

String RenderCounter::originalText() const
{
    if (RefPtr counterNode = m_counterNode.get())
        return textForNode(*counterNode);
    return emptyString();
}

void RenderCounter::enclosingCounterChanged(RenderElement& owner)
{
    if (!owner.shouldApplyStyleContainment() || owner.renderTreeBeingDestroyed())
        return;
    for (auto& text : descendantsOfType<RenderText>(owner)) {
        CheckedPtr counter = dynamicDowncast<RenderCounter>(text);
        if (!counter)
            continue;
        if (RefPtr counterNode = counter->m_counterNode.get()) {
            counterNode->removeRenderer(*counter);
            counter->view().addCounterNeedingUpdate(*counter);
        }
    }
}

void RenderCounter::updateCounter()
{
    if (!m_counterNode) {
        auto* container = parent();
        while (true) {
            if (!container)
                return;
            auto pseudoElementType = container->style().pseudoElementType();
            if (!container->isAnonymous() && !pseudoElementType)
                return;
            if (pseudoElementType)
                break;
            container = container->parent();
        }
        auto& counterNode = *makeCounterNode(*container, m_counter.identifier.value, true);
        calculateStartsOfReversedCounters(counterNode, m_counter.identifier.value);
        counterNode.addRenderer(const_cast<RenderCounter&>(*this));
    }

    setText(originalText(), true);
}

// Set while a list item reads its value, which can be in the middle of layout: no marker may be marked for layout then.
static bool s_isReadingListItemValue = false;

int RenderCounter::valueOfListItemCounter(RenderListItem& listItem)
{
    SetForScope isReading { s_isReadingListItemValue, true };
    auto& identifier = listItemIdentifier();
    auto& counterNode = *makeCounterNode(listItem, identifier, true);
    calculateStartsOfReversedCounters(counterNode, identifier);
    return counterNode.actsAsReset() ? counterNode.value() : counterNode.countInParent();
}

void RenderCounter::nodeValueChanged(CounterNode& node)
{
    enclosingCounterChanged(node.owner());

    CheckedPtr listItem = dynamicDowncast<RenderListItem>(node.owner());
    if (!listItem || s_isReadingListItemValue || listItem->beingDestroyed() || listItem->renderTreeBeingDestroyed())
        return;
    if (listItem->hasCounterNodeMap()) {
        // The node can be one of another counter. A node that is being made is not in the map yet.
        auto* listItemNode = counterMaps().find(*listItem)->value->get(listItemIdentifier());
        if (listItemNode && listItemNode != &node)
            return;
    }
    listItem->updateValue();
}

void RenderCounter::rendererCreated(RenderElement& renderer)
{
    if (!mayCount(renderer))
        return;
    if (auto* counters = countersOfViewIfExists(renderer.view()))
        counters->renderersNeedingNodes.add(renderer);
}

void RenderCounter::rendererWillBeDestroyed(RenderElement& renderer)
{
    if (renderer.hasCounterNodeMap()) {
        destroyCounterNodes(renderer);
        return;
    }
    // Without a node nobody after it has asked for the counter. The start of a reversed counter depends on it all the same.
    if (renderer.renderTreeBeingDestroyed() || !mayCount(renderer))
        return;
    if (auto* counters = countersOfViewIfExists(renderer.view()); counters && !counters->calculatedStarts.isEmptyIgnoringNullReferences())
        noteScopeChanged();
}

void RenderCounter::styleContainmentChanged(RenderElement& renderer)
{
    auto& view = renderer.view();
    if (!countersOfViewIfExists(view))
        return;
    // Any node of the tree can be in another scope now.
    for (auto& element : descendantsOfType<RenderElement>(view)) {
        if (element.hasCounterNodeMap())
            destroyCounterNodes(element);
    }
}

static void makeMissingCounterNodes(RenderElement& renderer, const CountersOfView& counters)
{
    // Nobody asks for counters of other names, and who does later finds the renderer.
    auto makeNode = [&](const AtomString& identifier) {
        if (!counters.identifiers.contains(identifier))
            return false;
        RenderCounter::noteScopeChanged();
        makeCounterNode(renderer, identifier, false);
        return true;
    };

    auto& directives = renderer.style().usedCounterDirectives().map;
    for (auto& identifier : directives.keys()) {
        if (identifier != listItemIdentifier())
            makeNode(identifier);
    }

    CheckedPtr listItem = dynamicDowncast<RenderListItem>(renderer);
    if (!listItem && !isListContainer(renderer) && !directives.contains(listItemIdentifier()))
        return;
    if (makeNode(listItemIdentifier()) && listItem)
        listItem->updateValue();
}

void RenderCounter::updateCounterNodes(RenderView& view)
{
    auto* counters = countersOfViewIfExists(view);
    if (!counters || view.renderTreeBeingDestroyed())
        return;

    // A new node that resets a counter takes the scope over from there, which removes the nodes after it: they are made
    // again in the next pass. That one removes none, as every node is made after the ones before it.
    for (unsigned pass = 0; pass < 3 && !counters->renderersNeedingNodes.isEmptyIgnoringNullReferences(); ++pass) {
        auto renderers = std::exchange(counters->renderersNeedingNodes, { });
        for (auto& renderer : renderers) {
            if (renderer.parent())
                makeMissingCounterNodes(renderer, *counters);
        }
    }

    for (auto entry : counters->calculatedStarts) {
        auto& node = entry.key;
        if (node.calculatedStartGeneration() == s_scopeGeneration)
            continue;
        node.setCalculatedStart(calculatedStartOfReversedCounter(node.owner(), entry.value), s_scopeGeneration);
    }
}

void RenderCounter::updateCountersNeedingUpdate(RenderView& view)
{
    // The value of a counter can depend on one that is updated after it, hence twice.
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (auto& counter : view.takeCountersNeedingUpdate())
            counter.updateCounter();
    }
}

// The node of a renderer went away, and the renderer may still count.
static void noteNodeIsMissing(CounterNode& node)
{
    auto& owner = node.owner();
    if (!node.hasDirective() || owner.beingDestroyed() || owner.renderTreeBeingDestroyed())
        return;
    if (auto* counters = countersOfViewIfExists(owner.view()))
        counters->renderersNeedingNodes.add(owner);
}

static void destroyCounterNodeWithoutMapRemoval(const AtomString& identifier, CounterNode& node)
{
    RefPtr<CounterNode> previous;
    for (RefPtr<CounterNode> child = node.lastDescendant(); child && child != &node; child = WTF::move(previous)) {
        previous = child->previousInPreOrder();
        protect(child->parent())->removeChild(*child);
        auto& ownerCounterMap = *counterMaps().find(child->owner())->value;
        ASSERT(ownerCounterMap.get(identifier) == child);
        ownerCounterMap.remove(identifier);
        RenderCounter::enclosingCounterChanged(child->owner());
        noteNodeIsMissing(*child);
    }
    if (RefPtr parent = node.parent())
        parent->removeChild(node);
    RenderCounter::enclosingCounterChanged(node.owner());
    noteNodeIsMissing(node);
}

void RenderCounter::destroyCounterNodes(RenderElement& owner)
{
    ASSERT(owner.hasCounterNodeMap());
    noteScopeChanged();
    auto& maps = counterMaps();
    ASSERT(maps.contains(owner));
    auto counterMap = maps.take(owner);
    for (auto& counterMapEntry : *counterMap)
        destroyCounterNodeWithoutMapRemoval(counterMapEntry.key, counterMapEntry.value);
    owner.setHasCounterNodeMap(false);
}

void RenderCounter::destroyCounterNode(RenderElement& owner, const AtomString& identifier)
{
    auto map = counterMaps().find(owner);
    if (map == counterMaps().end())
        return;
    auto node = map->value->take(identifier);
    if (!node)
        return;
    destroyCounterNodeWithoutMapRemoval(identifier, *node);
    // We do not delete the map here even if it is now empty because we expect to
    // reuse it. In order for a renderer to lose all its counters permanently,
    // a style change for the renderer involving removal of all counter
    // directives must occur, in which case, RenderCounter::destroyCounterNodes()
    // will be called.
}

void RenderCounter::rendererStyleChangedSlowCase(RenderElement& renderer, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle)
{
    RefPtr element = renderer.generatingElement();
    if (!element || !element->renderer())
        return; // cannot have generated content or if it can have, it will be handled during attaching

    noteScopeChanged();

    if (oldStyle && !oldStyle->usedCounterDirectives().map.isEmpty()) {
        auto& oldCounterDirectives = oldStyle->usedCounterDirectives();
        if (auto& newCounterDirectives = newStyle.usedCounterDirectives().map; !newCounterDirectives.isEmpty()) {
            // A list resets list-item only while counter-reset is none, which the directives of list-item do not say.
            if (isListContainer(renderer) && oldStyle->counterReset().isNone() != newStyle.counterReset().isNone())
                RenderCounter::destroyCounterNode(renderer, listItemIdentifier());
            for (auto& keyValue : newCounterDirectives) {
                auto existingEntry = oldCounterDirectives.map.find(keyValue.key);
                if (existingEntry != oldCounterDirectives.map.end()) {
                    // The directives hold the integer of a reversed counter, but not that it is reversed, or that it has none.
                    if (existingEntry->value == keyValue.value && reversalOfCounterReset(*oldStyle, keyValue.key) == reversalOfCounterReset(newStyle, keyValue.key))
                        continue;
                }
                // A list or an item has a node for list-item also when the old style did not name it.
                RenderCounter::destroyCounterNode(renderer, keyValue.key);
                // We must create this node here, because the changed node may be a node with no display such as
                // as those created by the increment or reset directives and the re-layout that will happen will
                // not catch the change if the node had no children.
                makeCounterNode(renderer, keyValue.key, false);
            }
            // Destroying old counters that do not exist in the new counterDirective map.
            for (auto& key : oldCounterDirectives.map.keys()) {
                if (!newCounterDirectives.contains(key))
                    RenderCounter::destroyCounterNode(renderer, key);
            }
        } else {
            if (renderer.hasCounterNodeMap())
                RenderCounter::destroyCounterNodes(renderer);
        }
    } else {
        if (renderer.hasCounterNodeMap())
            RenderCounter::destroyCounterNodes(renderer);

        for (auto& key : newStyle.usedCounterDirectives().map.keys()) {
            // We must create this node here, because the added node may be a node with no display such as
            // as those created by the increment or reset directives and the re-layout that will happen will
            // not catch the change if the node had no children.
            makeCounterNode(renderer, key, false);
        }
    }
}

bool RenderCounter::showsNothing() const
{
    return m_counter.separator.value.isEmpty() && counterStyle()->text(1, writingMode()).isEmpty();
}

Ref<CSSRegisteredCounterStyle> RenderCounter::counterStyle() const
{
    return document().counterStyleRegistry().resolvedCounterStyle(m_counter.style);
}

} // namespace WebCore

#if ENABLE(TREE_DEBUGGING)

void showCounterRendererTree(const WebCore::RenderObject* renderer, ASCIILiteral counterName)
{
    if (!renderer)
        return;
    auto* root = renderer;
    while (root->parent())
        root = root->parent();

    AtomString identifier { counterName };
    for (auto* current = root; current; current = current->nextInPreOrder()) {
        auto* element = dynamicDowncast<WebCore::RenderElement>(*current);
        if (!element)
            continue;
        fprintf(stderr, "%c", (current == renderer) ? '*' : ' ');
        for (auto* ancestor = current; ancestor && ancestor != root; ancestor = ancestor->parent())
            fprintf(stderr, "    ");
        fprintf(stderr, "%p N:%p P:%p PS:%p NS:%p C:%p\n",
            current, current->node(), current->parent(), current->previousSibling(),
            current->nextSibling(), element->hasCounterNodeMap() ?
            !counterName.isNull() ? WebCore::counterMaps().find(*downcast<WebCore::RenderElement>(current))->value->get(identifier) : (WebCore::CounterNode*)1 : (WebCore::CounterNode*)0);
    }
    fflush(stderr);
}

#endif // NDEBUG
