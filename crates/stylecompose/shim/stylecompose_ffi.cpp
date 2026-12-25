// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over the style composer (WebCore::StyleCompose) on a document without a page, for the Rust API in src/lib.rs.
// Documents and nodes are the raw `WebCore::Node*` handles of domtree's C ABI. Every function runs on the process's engine
// thread (margen_wtf::engine), after the composer is registered.
#include "config.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "DocumentUpdateDriver.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "G4StyleServices.h"
#include "NodeInlines.h"
#include "StyleDocumentScope.h"
#include "StylePipeline.h"
#include "StyleStandaloneViewport.h"
#include <margen/rendertree.h>
#include <optional>

namespace {

struct ComposedDocument;

}

// The handles of margen/domtree.h stay opaque here, as margen/rendertree.h was included with them; engineNode() gives the
// engine object.
#define MARGEN_STYLECOMPOSE_HANDLE_TYPES
typedef ComposedDocument margen_style_composer;
#include <margen/stylecompose.h>

// Every C function defined here is declared in margen/stylecompose.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

Node* engineNode(margen_dom_node* node)
{
    return reinterpret_cast<Node*>(node);
}

std::optional<Style::StandaloneViewport> viewportOf(Document& document)
{
    if (auto* environment = Style::documentScope(document).standaloneEnvironment())
        return environment->viewport();
    return std::nullopt;
}

// A document with a composer attached: the document, the frame view its render tree reads the viewport from, and the
// viewport the tree was last brought up to date with.
struct ComposedDocument {
    Ref<Document> document;
    margen_render_frame_view* frameView;
    std::optional<Style::StandaloneViewport> viewport;
};

// Runs `job` and says what the style pipeline did meanwhile.
template<typename Job> margen_style_composer_work workOf(NOESCAPE const Job& job)
{
    auto before = StyleCompose::StylePipeline::statistics();
    job();
    auto after = StyleCompose::StylePipeline::statistics();
    return {
        after.treesResolved - before.treesResolved,
        after.elementsResolved - before.elementsResolved,
        after.renderersCreated - before.renderersCreated,
    };
}

} // namespace

void margen_style_composer_register(void)
{
    StyleCompose::initializeG4StyleServices();
    StyleCompose::registerUpdateDriverForComposedDocuments();
}

margen_style_composer* margen_style_composer_attach(margen_dom_node* documentNode, bool updateNow, margen_style_composer_work* work, int* status)
{
    // The frame view is refused for the same reasons as a composer: not a document, no viewport, a render tree already.
    auto* frameView = margen_render_frame_view_attach(documentNode, status);
    if (!frameView)
        return nullptr;
    Ref document = downcast<Document>(*engineNode(documentNode));
    auto* composed = new ComposedDocument { document, frameView, viewportOf(document) };
    *work = workOf([&] {
        StyleCompose::startComposingDocument(document, updateNow ? StyleCompose::FirstStyleUpdate::Now : StyleCompose::FirstStyleUpdate::WhenNeeded);
    });
    return composed;
}

void margen_style_composer_update(margen_style_composer* composer, margen_style_composer_work* work)
{
    Ref document = composer->document;
    *work = workOf([&] {
        // Another viewport changes the lengths measured against it (`10vw`) in any style, so every style is resolved again.
        // The style scope has evaluated the media queries already.
        auto viewport = viewportOf(document);
        if (viewport != composer->viewport) {
            composer->viewport = viewport;
            margen_render_frame_view_update_size(composer->frameView);
            DOMLayerRegistry::style().updateDriver(document).scheduleFullStyleRebuild();
        }
        // Nothing loads here: a style sheet that is still pending would stay so, and is not waited for.
        document->updateStyleIfNeededIgnoringPendingStylesheets();
    });
}

void margen_style_composer_detach(margen_style_composer* composer)
{
    StyleCompose::stopComposingDocument(composer->document);
    margen_render_frame_view_detach(composer->frameView);
    delete composer;
}

bool margen_style_composer_has_node(margen_style_composer* composer, margen_dom_node* node)
{
    return &engineNode(node)->document() == composer->document.ptr();
}
