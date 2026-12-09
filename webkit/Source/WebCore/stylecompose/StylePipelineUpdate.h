// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 P11: application of a resolved update's document-level changes. The render tree updater applies the element
// and text records itself (it is the renderer construction); the root changes go out through the action client of the
// resolution session that produced the update (P11b), the same interface the style scope uses for its dependency
// invalidations, so that every renderer-side effect of style resolution leaves the lower layer through one interface.

namespace WebCore {

namespace Style {
class StyleInvalidationClient;
class Update;
}

namespace StyleCompose {

// Publishes the update's initial containing block style (Update::initialContainingBlockUpdate) as
// StyleInvalidationClient::publishRootStyleChanges. No-op when the update carries none.
void publishRootStyleChanges(Style::StyleInvalidationClient&, const Style::Update&);

} // namespace StyleCompose
} // namespace WebCore
