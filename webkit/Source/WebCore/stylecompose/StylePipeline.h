// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 P11: the compose entry for one style recalculation of a document. It owns the order in which the lower
// style resolution (Style::TreeResolver and the Resolver family below it) and the render tree application
// (RenderTreeUpdater) interleave: resolve, apply an update and lay out when container queries or anchor
// positioned boxes need geometry, resolve again, then apply the last update. The existing orchestration is the
// implementation; this header only names it as the single call the document's update driver makes.

#include <memory>

namespace WebCore {

class Document;

namespace Style {
class ComputedStyle;
class StyleInvalidationClient;
class Update;
struct StyleViewportInputs;
}

namespace StyleCompose {

class StylePipeline {
public:
    // What the pipeline needs from the document entry, which alone may touch the Document's private lifecycle
    // state. Each operation is one step of the sequence the entry used to run inline between the resolver's passes.
    class Host {
    public:
        // Applies the update produced so far, then runs the layout that lets the remaining resolution proceed. The client
        // is the resolution session's action client: the application sends its renderer-side actions through it.
        virtual void applyInterleavedUpdate(std::unique_ptr<Style::Update>&&, Style::StyleInvalidationClient&) = 0;
        // Resolution is complete. updateSize is the entry count of the update about to be applied (0 for none).
        virtual void styleResolutionDidComplete(unsigned updateSize) = 0;
        // Applies the last update. Runs before the resolver is destroyed, as it always did.
        virtual void applyFinalUpdate(std::unique_ptr<Style::Update>&&, Style::StyleInvalidationClient&) = 0;

    protected:
        ~Host() = default;
    };

    // Resolves every pending style of the document, interleaving layout as often as the resolver asks, and
    // applies the resulting updates through the host. pendingUpdate carries updates (text and SVG renderer
    // updates) queued before the pass.
    static void resolveTree(Document&, std::unique_ptr<Style::Update>&& pendingUpdate, Host&);

    // The style of the initial containing block / document box (the lower resolveDocumentStyle) followed by the
    // renderer application that belongs to compose: a paginated view with a multi-column flow takes its column
    // progression from the new style. Requires a living render tree. (Was Style::resolveForDocument, T-P1-document.)
    static Style::ComputedStyle resolveDocumentStyle(const Document&);

    // Runs the lower root propagation (Adjuster::computeRootPropagation) over the pending update and the view facts of the
    // resolution session's current generation, and records the changes in the update: initial containing block first,
    // then the document element. (Was Adjuster::propagateToDocumentElementAndInitialContainingBlock, T-P1-adjuster.)
    static void propagateRootToUpdate(Style::Update&, const Document&, const Style::StyleViewportInputs&);

    // Counters since process start, read by the plumbing check: every tree resolution that went through the
    // pipeline, and the updates it applied between interleaved layouts.
    struct Statistics {
        unsigned treesResolved { 0 };
        unsigned interleavedUpdatesApplied { 0 };
        unsigned finalUpdatesApplied { 0 };
    };
    static Statistics statistics();
};

} // namespace StyleCompose
} // namespace WebCore
