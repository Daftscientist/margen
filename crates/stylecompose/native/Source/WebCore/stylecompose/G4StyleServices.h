// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// stylecompose: integrated (upper) G4 style services. Lower cssstyle code never calls
// these; it receives its theme/provider/client explicitly through a session. Compose
// code (P1-P11 adapters) obtains the integrated implementations here.

namespace WebCore {
class Document;
}

namespace WebCore::Style {
class StyleTheme;
}

namespace WebCore::StyleCompose {

// Called once from the engine bootstrap (Margen Engine initialization, G7/lead hook),
// before any style resolution. Explicit and referenced, so it survives thin archives;
// idempotent. There is no lazy or static-initializer fallback.
WEBCORE_EXPORT void initializeG4StyleServices();
WEBCORE_EXPORT bool g4StyleServicesInitialized();

// The style composer's registrations with the style layer, made by the composition root (Margen::composeEngine) before
// the DOM layers are registered and before the first document gets render state. Explicit, idempotent, no static
// initializers. A program that drives the style composer itself (a crate test) calls them the same way.
//  - registerUpdateDriver(): each document's update driver (style resolution, render tree update, layout) is the one
//    held by the document's render state. Until it is registered, asking the style layer for a driver is a fatal error.
//    It also lets the render tree's teardown cancel the CSS animations and transitions the composer creates.
//  - registerComputedStyleServices(): getComputedStyle() and computedStyleMap() answer with the used-value extractor.
//    Until it is registered, they answer as for an element without computed style.
WEBCORE_EXPORT void registerUpdateDriver();
WEBCORE_EXPORT void registerComputedStyleServices();

// For a program that composes some documents and not others, each without a page (this crate's Rust API). The update driver
// is registered once with registerUpdateDriverForComposedDocuments(): a document gets this composer's driver from
// startComposingDocument() to stopComposingDocument(), and the style layer's renderer-free driver otherwise. In the same way
// getComputedStyle() reads used values from the renderers of a composed document that a layout engine lays out, and gives
// computed values, as before, for a document that is not composed. In a program that called registerUpdateDriver(), every
// document has this composer's driver already and that stays so.
// CSS transitions and animations run in composed documents when the animation layer is registered. It need not be.
//  - startComposingDocument(): gives the document a render tree. The document must have a frame view and no render tree.
//  - stopComposingDocument(): destroys the tree. The frame view must still be there.
WEBCORE_EXPORT void registerUpdateDriverForComposedDocuments();
// The first style update resolves every style and makes every renderer: at once, or when something first asks for a style or
// a layout.
enum class FirstStyleUpdate : bool { WhenNeeded, Now };
WEBCORE_EXPORT void startComposingDocument(Document&, FirstStyleUpdate);
WEBCORE_EXPORT void stopComposingDocument(Document&);

} // namespace WebCore::StyleCompose
