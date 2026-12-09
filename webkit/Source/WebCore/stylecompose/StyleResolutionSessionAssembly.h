// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 P11b: the explicit session of one style resolution pass. Compose assembles it from the pieces the other G4 packages
// merged: the document's render facts provider (P1/P2/P4: StyleScopeInvalidationServices bound to the document's style
// scope), the session's own action client (P3: StyleInvalidationClient), the theme (P0/P6/P7), the pass's anchor
// positioning state (P4/P11: the traversal's TreeResolutionState) and the viewport inputs of the current render
// generation. The lower resolver, adjuster, builder, length contexts and container query evaluator receive the lower view
// (Style::StyleResolutionSession) through their resolution contexts; nothing below reads a process-wide provider.
//
// Generations. The inputs carry borrowed style pointers (the initial containing block's box style) and sizes read from
// the render tree. Compose changes the render tree between passes of one resolution (it applies the update produced so
// far, which replaces the view's style, and lays out), so it refreshes the session after each such application:
// refresh() advances the generation and re-reads the viewport inputs. A resolution that never interleaves layout keeps
// generation 0.

#include "StyleRenderInputs.h"
#include "StyleResolutionSession.h"
#include <memory>
#include <wtf/CheckedRef.h>

namespace WebCore {

class Document;

namespace StyleCompose {

// The integrated action client: the renderer-side effects of style resolution (invalidating renderers, scheduling a
// style pass, publishing the initial containing block, refreshing the render view's font cascade). Each operation is the
// body the process-wide scope invalidation adapter had; a client is owned by the session (or by the document's services)
// that uses it and holds no state of its own.
class LiveInvalidationClient final : public Style::StyleInvalidationClient {
public:
    explicit LiveInvalidationClient(Document&);

    void applyInvalidations(std::span<const Style::StyleInvalidation>) final;
    void requestStylePass(OptionSet<Style::StyleInvalidationReason>) final;
    void publishRootStyleChanges(const Style::StyleRootStyleChanges&) final;
    void updateRenderViewFontCascade() final;

private:
    CheckedRef<Document> m_document;
};

class ResolutionSession {
    WTF_MAKE_NONCOPYABLE(ResolutionSession);
    WTF_MAKE_NONMOVABLE(ResolutionSession);
public:
    // Creates the session's action client. Replaceable so that a test (or any decorator) can observe every action a
    // session sends; nullptr restores the live client. Returns the previous factory.
    using ClientFactory = std::unique_ptr<Style::StyleInvalidationClient> (*)(Document&);
    static ClientFactory setClientFactory(ClientFactory);

    ResolutionSession(Document&, Style::StyleAnchorPositionedStates&);
    ~ResolutionSession();

    const Style::StyleResolutionSession& lower() const LIFETIME_BOUND { return m_lower; }
    Style::StyleInvalidationClient& client() LIFETIME_BOUND { return *m_client; }
    Style::StyleResolutionGeneration generation() const { return m_inputs.generation; }

    // A layout generation completed: advance the generation and re-read the inputs that depend on the render tree.
    void refresh();

    // Counters since process start (read by the plumbing check).
    struct Statistics {
        unsigned sessionsAssembled { 0 };
        unsigned refreshes { 0 };
    };
    static Statistics statistics();

private:
    CheckedRef<Document> m_document;
    std::unique_ptr<Style::StyleInvalidationClient> m_client;
    Style::StyleResolutionInputs m_inputs;
    Style::StyleResolutionSession m_lower;
};

} // namespace StyleCompose
} // namespace WebCore
