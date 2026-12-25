/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * How the Window (shim/window.cpp) and its Layout engine (src/layout.rs) work together. Not part of the public API: libmargen
 * does not export these functions.
 */
#ifndef MARGEN_WINDOW_LAYOUT_H
#define MARGEN_WINDOW_LAYOUT_H

#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * What the Layout engine does for a window. Every function is called on the document thread, with the document node lent for
 * the call.
 */
typedef struct margen_window_layout {
    /*
     * A window with the Layout engine opened: its document has a render tree and keeps its layout until `closed`. The document
     * has its content and its environment (the viewport) already.
     */
    void (*opened)(margen_dom_node* document);
    /* The window closed. Its layout goes, and with it what the layout keeps alive. */
    void (*closed)(margen_dom_node* document);
} margen_window_layout;

/* Connects the engine; the struct is copied. Called once, before the first window opens. */
void margen_window_set_layout(const margen_window_layout* layout);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WINDOW_LAYOUT_H */
