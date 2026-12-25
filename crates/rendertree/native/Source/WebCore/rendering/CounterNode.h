/*
 * Copyright (C) 2005 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2006, 2007 Apple Inc. All rights reserved.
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

#pragma once

#include <wtf/CheckedPtr.h>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/RefCounted.h>
#include <wtf/WeakPtr.h>

// This implements a counter tree that is used for finding parents in counters() lookup,
// and for propagating count changes when nodes are added or removed.

// Parents represent unique counters and their scope, which are created either explicitly
// by "counter-reset" style rules or implicitly by referring to a counter that is not in scope.
// Such nodes are tagged as "reset" nodes, although they are not all due to "counter-reset".

// Not that render tree children are often counter tree siblings due to counter scoping rules.

namespace WebCore {

class RenderCounter;
class RenderElement;
struct CounterPlan;

class CounterNode : public RefCounted<CounterNode>, public CanMakeSingleThreadWeakPtr<CounterNode> {
public:
    enum class Type : uint8_t { Increment, Reset, Set };

    static Ref<CounterNode> create(RenderElement&, const CounterPlan&);
    ~CounterNode();
    bool actsAsReset() const { return hasResetType() || !m_parent; }
    bool hasResetType() const { return m_type.contains(Type::Reset); }
    bool hasSetType() const { return m_type.contains(Type::Set); }
    // Whether counter-reset, counter-increment, counter-set or a list item made the node. If not, only a use of the counter did.
    bool hasDirective() const { return m_hasDirective; }
    int value() const { return m_value; }
    int countInParent() const { return m_countInParent; }

    // A reversed counter that counter-reset gives no integer (reversed(name)) starts at a value that depends on the
    // elements in its scope, which only the render tree knows: RenderCounter calculates it and hands it over here
    // (CSS Lists 3, "Instantiating Counters"). Until then value() holds the counter's value as if the start were 0.
    bool startIsCalculated() const { return m_startIsCalculated; }
    // The generation of the render tree's counter scopes (RenderCounter::noteScopeChanged) the start was calculated
    // for; 0 when it has not been calculated.
    unsigned calculatedStartGeneration() const { return m_calculatedStartGeneration; }
    void setCalculatedStart(int start, unsigned generation);
    RenderElement& NODELETE owner() const;
    void NODELETE addRenderer(RenderCounter&);
    void NODELETE removeRenderer(RenderCounter&);

    // Invalidates the text in the renderers of this counter, if any.
    void resetRenderers();

    CounterNode* parent() const { return const_cast<CounterNode*>(m_parent.get()); }
    CounterNode* previousSibling() const { return const_cast<CounterNode*>(m_previousSibling.get()); }
    CounterNode* nextSibling() const { return const_cast<CounterNode*>(m_nextSibling.get()); }
    CounterNode* firstChild() const { return const_cast<CounterNode*>(m_firstChild.get()); }
    CounterNode* lastChild() const { return const_cast<CounterNode*>(m_lastChild.get()); }
    CounterNode* NODELETE lastDescendant() const;
    CounterNode* NODELETE previousInPreOrder() const;
    CounterNode* NODELETE nextInPreOrder(const CounterNode* stayWithin = nullptr) const;
    CounterNode* NODELETE nextInPreOrderAfterChildren(const CounterNode* stayWithin = nullptr) const;

    void insertAfter(CounterNode& newChild, CounterNode* beforeChild, const AtomString& identifier);
    // identifier must match the identifier of this counter.
    void removeChild(CounterNode&);

private:
    CounterNode(RenderElement&, const CounterPlan&);
    int NODELETE computeCountInParent() const;
    // What this node adds to the counter it is in the scope of: the increment, which for a list item's automatic
    // increment is 1, or -1 in a reversed counter.
    int NODELETE incrementInParent() const;
    // Invalidates the text in the renderer of this counter, if any,
    // and in the renderers of all descendants of this counter, if any.
    void resetThisAndDescendantsRenderers();
    void recount();

    OptionSet<Type> m_type { };
    int m_value;
    // What the owner's counter-increment and counter-set say, kept apart from m_value (the value after both) for the
    // calculation of a reversed counter's start.
    int m_increment { 0 };
    std::optional<int> m_set;
    unsigned m_calculatedStartGeneration { 0 };
    // The increment is the one a list item has when counter-increment does not name list-item: 1, or -1 in a reversed counter.
    bool m_incrementIsAutomatic { false };
    // The counter this node starts (or, with no reset type, the counter it is the root of) counts down.
    bool m_isReversed { false };
    bool m_startIsCalculated { false };
    bool m_hasDirective { false };
    int m_countInParent { 0 };
    SingleThreadWeakRef<RenderElement> m_owner;
    SingleThreadWeakPtr<RenderCounter> m_rootRenderer;

    SingleThreadWeakPtr<CounterNode> m_parent;
    SingleThreadWeakPtr<CounterNode> m_previousSibling;
    SingleThreadWeakPtr<CounterNode> m_nextSibling;
    SingleThreadWeakPtr<CounterNode> m_firstChild;
    SingleThreadWeakPtr<CounterNode> m_lastChild;
};

// What one element does to one counter, worked out from the used values of counter-reset, counter-increment and
// counter-set (and from the list item's own increment) before the element's node is placed in the counter tree.
struct CounterPlan {
    OptionSet<CounterNode::Type> type;
    // The counter's value on the element, after the reset, the increment and the set. For a counter whose start is
    // calculated the reset counts as 0: the start is added when it is known.
    int value { 0 };
    int increment { 0 };
    // A list item that counter-increment does not name list-item for: `increment` is the placeholder 1, and
    // the real one follows from the counter the item is in the scope of.
    bool incrementIsAutomatic { false };
    std::optional<int> set;
    bool isReversed { false };
    bool startIsCalculated { false };
    bool hasDirective { false };
};

} // namespace WebCore

#if ENABLE(TREE_DEBUGGING)
// Outside the WebCore namespace for ease of invocation from the debugger.
void showCounterTree(const WebCore::CounterNode*);
#endif
