// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 S11: explicit inputs of one lower style resolution pass. Integrated and detached
// callers construct it the same way: a detached caller passes the Detached* provider
// and client (real no-render-tree semantics), the integrated engine its live adapters.
// Traversal, retry and rebuild registries stay in stylecompose's TreeResolutionState.

#include <WebCore/ResolvedScopedName.h>
#include "StyleAnchorInputs.h"
#include "StyleInvalidationClient.h"
#include "StyleRenderFactsProvider.h"
#include <wtf/HashMap.h>
#include <wtf/HashSet.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/UniqueRef.h>
#include <wtf/WeakPtr.h>

namespace WebCore {
class WeakPtrImplWithEventTargetData;
class WeakStyleable; // P9 makes the identity half of Styleable.h lower.
namespace Style {
class StyleTheme;

// Lower part of TreeResolutionState: copied exactly from AnchorPositionEvaluator.h's
// AnchorElements / AnchorPositionedState / AnchorPositionedStates. P4 makes those
// names aliases of these and P11 makes TreeResolutionState hold this map.
using StyleAnchorElements = HashMap<ResolvedScopedName, WeakPtr<WebCore::Element, WebCore::WeakPtrImplWithEventTargetData>>;

struct StyleAnchorPositionedState {
    StyleAnchorElements anchorElements;
    HashSet<ResolvedScopedName> anchorNames;
    AnchorPositionResolutionStage stage;

    WTF_MAKE_STRUCT_TZONE_ALLOCATED(StyleAnchorPositionedState);
};

using StyleAnchorPositionedStates = HashMap<WebCore::WeakStyleable, UniqueRef<StyleAnchorPositionedState>>;

struct StyleResolutionSession {
    const StyleResolutionInputs& inputs;
    const StyleRenderFactsProvider& facts;
    StyleInvalidationClient& invalidation;
    StyleTheme& theme;
    // Borrowed from the traversal's state; lives for the whole pass, including
    // layout interleaving (generation refreshes).
    StyleAnchorPositionedStates& anchorPositionedStates;

    StyleResolutionGeneration generation() const { return inputs.generation; }
};

} // namespace Style
} // namespace WebCore
