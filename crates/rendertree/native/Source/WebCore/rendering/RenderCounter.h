/*
 * Copyright (C) 2004 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2006-2022 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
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

#include "RenderText.h"
#include "StyleContent.h"

namespace WebCore {

class CSSRegisteredCounterStyle;
class CounterNode;
class RenderListItem;
class RenderView;

class RenderCounter final : public RenderText {
    WTF_MAKE_TZONE_ALLOCATED(RenderCounter);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(RenderCounter);
public:
    RenderCounter(Document&, const Style::Content::Counter&);
    virtual ~RenderCounter();

    static void destroyCounterNodes(RenderElement&);
    static void destroyCounterNode(RenderElement&, const AtomString& identifier);
    static void rendererStyleChanged(RenderElement&, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle);

    // The value of the list-item counter on a list item, which is the number its marker shows.
    static int valueOfListItemCounter(RenderListItem&);
    // Something that can change what a counter's scope holds happened: a renderer was added, removed or restyled.
    // A reversed counter that has to calculate its start (counter-reset: reversed(name)) does so again in the next update, or
    // when it is next used.
    static void noteScopeChanged();
    static unsigned scopeGeneration();

    // A renderer that may count is new. Its node is made in the next update, when it is in its place in the tree.
    static void rendererCreated(RenderElement&);
    static void rendererWillBeDestroyed(RenderElement&);
    // An element begins or ends to have style containment, where the scopes of counters end.
    static void styleContainmentChanged(RenderElement&);

    // Brings the counter nodes of a tree up to date with its renderers, and the starts of reversed counters with their scopes.
    // The counters that show another number then need an update. Without changes, and without counters, it does nothing.
    static void updateCounterNodes(RenderView&);

    // Gives the counters that need it their new text, outside of an update of the tree.
    static void updateCountersNeedingUpdate(RenderView&);

    // The value of a node changed: tells whoever shows it and does not use the node itself.
    static void nodeValueChanged(CounterNode&);

    // The value of a counter on an element with style containment changed, or the counter went away. The counters used inside
    // the element can show that value, so they are updated.
    static void enclosingCounterChanged(RenderElement&);

    void updateCounter();
    // Whether the counter never has text, as with the counter style `none`. The text of a counter is only known once the whole
    // tree is there: what has to know before that whether there is something to see asks this instead of the text.
    bool showsNothing() const;
    bool canBeSelectionLeaf() const final { return false; }

private:
    void willBeDestroyed() override;
    static void rendererStyleChangedSlowCase(RenderElement&, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle);
    
    ASCIILiteral renderName() const override;
    String originalText() const override;

    Ref<CSSRegisteredCounterStyle> counterStyle() const;
    String textForNode(CounterNode&) const;

    Style::Content::Counter m_counter;
    SingleThreadWeakPtr<CounterNode> m_counterNode;
    SingleThreadWeakPtr<RenderCounter> m_nextForSameCounter;
    friend class CounterNode;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_RENDER_OBJECT(RenderCounter, isRenderCounter())

#if ENABLE(TREE_DEBUGGING)
// Outside the WebCore namespace for ease of invocation from the debugger.
void showCounterRendererTree(const WebCore::RenderObject*, ASCIILiteral counterName = { });
#endif
