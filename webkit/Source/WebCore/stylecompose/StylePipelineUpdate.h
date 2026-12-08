// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 P11: application of a resolved update's document-level changes. The render tree updater applies the element
// and text records itself (it is the renderer construction); the root changes go out through the document's
// style action client, the same client the style scope uses for its dependency invalidations, so that every
// renderer-side effect of style resolution leaves the lower layer through one interface.

namespace WebCore {

class Document;

namespace Style {
class Update;
}

namespace StyleCompose {

// Publishes the update's initial containing block style (Update::initialContainingBlockUpdate) as
// StyleInvalidationClient::publishRootStyleChanges. No-op when the update carries none. The client is created for
// this application, so each interleaved layout generation reads the view as it is at that point.
void publishRootStyleChanges(Document&, const Style::Update&);

} // namespace StyleCompose
} // namespace WebCore
