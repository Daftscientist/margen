// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/EditingBoundary.h>
#include <WebCore/Position.h>
#include <WebCore/TextAffinity.h>
#include <utility>

namespace WebCore {

class PositionIterator;
class RenderElement;
class RenderObject;
class RenderText;

struct InlineBoxAndOffset;

enum class TextDirection : bool;

// G3 Z2, Z36: the layout-dependent half of Position. These were members of Position, declared in dom/Position.h and defined here
// (rendering/editing/PositionLayout.cpp, which reads line boxes and renderers); domtree cannot define them, so they are free functions of
// the render layer. Bodies unchanged (the receiver is the first argument).

// Returns the renderer and fragment-local offset for the position, correctly handling first-letter text fragment splits where the DOM
// text node's renderer is the remaining fragment rather than the first-letter fragment.
std::pair<RenderObject*, unsigned> rendererAndOffset(const Position&);
std::pair<RenderText*, unsigned> resolvedTextRendererAndOffset(const Position&);

// These aren't really basic "position" operations. More high level editing helper functions.
WEBCORE_EXPORT Position leadingWhitespacePosition(const Position&, Affinity, bool considerNonCollapsibleWhitespace = false);
WEBCORE_EXPORT Position trailingWhitespacePosition(const Position&, Affinity, bool considerNonCollapsibleWhitespace = false);

// These return useful visually equivalent positions.
WEBCORE_EXPORT Position upstream(const Position&, EditingBoundaryCrossingRule = CannotCrossEditingBoundary);
WEBCORE_EXPORT Position downstream(const Position&, EditingBoundaryCrossingRule = CannotCrossEditingBoundary);

bool isCandidate(const Position&, AllowUserSelectNone = AllowUserSelectNone::No);
bool isCandidate(const PositionIterator&, AllowUserSelectNone = AllowUserSelectNone::No);
bool isRenderedCharacter(const Position&);
bool rendersInDifferentPosition(const Position&, const Position&);

InlineBoxAndOffset inlineBoxAndOffset(const Position&, Affinity);
InlineBoxAndOffset inlineBoxAndOffset(const Position&, Affinity, TextDirection primaryDirection);

TextDirection primaryDirection(const Position&);

bool hasRenderedNonAnonymousDescendantsWithHeight(const RenderElement&);

Position previousCharacterPosition(const Position&, Affinity);

} // namespace WebCore
