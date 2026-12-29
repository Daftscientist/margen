/* SPDX-License-Identifier: MIT OR Apache-2.0 */
/* Copyright (c) 2026 Margen contributors */

typedef struct margen_window margen_window;

typedef int32_t margen_engine;
#define MARGEN_ENGINE_STYLE ((margen_engine)0)
#define MARGEN_ENGINE_LAYOUT ((margen_engine)1)
#define MARGEN_ENGINE_ANIMATIONS ((margen_engine)3)

/* margen_window_advance() is planned: a name in a comment is no declaration. */
MARGEN_API margen_status margen_window_new(const margen_window_init* init, margen_window** result);
MARGEN_API struct margen_document* margen_window_document(margen_window* self);
