// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StylePipeline.h"

#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "HTMLBodyElement.h"
#include "Pagination.h"
#include "RenderMultiColumnFlow.h"
#include "RenderView.h"
#include "StyleAdjuster.h"
#include "StyleChange.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleEnvironment.h"
#include "StyleResolveForDocument.h"
#include "StyleRenderInputs.h"
#include "StyleResolver.h"
#include "StyleTreeResolver.h"
#include "StyleUpdate.h"

namespace WebCore::StyleCompose {

using namespace Style;

static StylePipeline::Statistics s_statistics;

StylePipeline::Statistics StylePipeline::statistics()
{
    return s_statistics;
}

void StylePipeline::didResolveElement()
{
    ++s_statistics.elementsResolved;
}

void StylePipeline::didCreateRenderer()
{
    ++s_statistics.renderersCreated;
}

void StylePipeline::resolveTree(Document& document, std::unique_ptr<Update>&& pendingUpdate, Host& host)
{
    ++s_statistics.treesResolved;

    // The resolver outlives the last application: its destructor finishes the anchor positioning state of the pass.
    TreeResolver resolver(document, WTF::move(pendingUpdate));
    auto styleUpdate = resolver.resolve();

    while (resolver.needsInterleavedLayout()) {
        if (styleUpdate) {
            ++s_statistics.interleavedUpdatesApplied;
            host.applyInterleavedUpdate(WTF::move(styleUpdate), resolver.session().client());
            // The application replaced the view's style and the layout moved boxes: a new render generation. The session's
            // inputs and facts are refreshed before the resolver reads them again.
            resolver.session().refresh();
        }

        styleUpdate = resolver.resolve();
    }

    host.styleResolutionDidComplete(styleUpdate ? styleUpdate->size() : 0);

    if (styleUpdate) {
        ++s_statistics.finalUpdatesApplied;
        host.applyFinalUpdate(WTF::move(styleUpdate), resolver.session().client());
    }
}

// T-P1-document: the lower style, then the renderer application: a paginated view with a multi-column flow takes its
// column progression from the new style (the old function did this between setting the columns and the font).
ComputedStyle StylePipeline::resolveDocumentStyle(const Document& document)
{
    ASSERT(document.hasLivingRenderTree());

    auto documentStyle = Style::resolveDocumentStyle(document);

    if (document.styleEnvironment()->viewPagination().mode != PaginationMode::Unpaginated) {
        CheckedRef renderView = *renderViewOf(document);
        if (renderView->multiColumnFlow())
            renderView->updateColumnProgressionFromStyle(documentStyle);
    }

    return documentStyle;
}

// T-P1-adjuster: reads the pending Update and the live box tree, runs the lower calculation and records its changes in
// the Update in the order the old function did (initial containing block first, then the document element).
void StylePipeline::propagateRootToUpdate(Update& update, const Document& document, const StyleViewportInputs& viewport)
{
    RefPtr body = document.body();
    auto* bodyStyle = body ? update.elementStyle(*body) : nullptr;
    auto* documentElementStyle = update.elementStyle(*document.documentElement());

    if (!documentElementStyle)
        return;

    // Detached facts over a living render tree are an error: fail loudly rather than skip the propagation.
    // The propagation reads the view's own writing mode and style; a document that has a living render tree always reports both.
    RELEASE_ASSERT(viewport.rootWritingMode && viewport.renderViewStyle);

    auto changes = Adjuster::computeRootPropagation({
        *documentElementStyle,
        bodyStyle,
        *viewport.rootWritingMode,
        *viewport.renderViewStyle,
        document.styleEnvironment()->viewPagination().mode
    });

    if (changes.initialContainingBlockUpdate)
        update.addInitialContainingBlockUpdate(WTF::move(changes.initialContainingBlockUpdate));

    if (changes.documentElement) {
        auto* documentElementUpdate = update.elementUpdate(*document.documentElement());
        if (!documentElementUpdate) {
            update.addElement(protect(*document.documentElement()), nullptr, { Style::ComputedStyle::clonePtr(*documentElementStyle) });
            documentElementUpdate = update.elementUpdate(*document.documentElement());
        }
        documentElementUpdate->style->setWritingMode(changes.documentElement->writingMode);
        documentElementUpdate->style->setDirection(changes.documentElement->direction);
        documentElementUpdate->changes.add(Change::Inherited);
    }
}

} // namespace WebCore::StyleCompose
