// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace Margen {

// The composition root (G7 design D2, S13): installs every engine layer once, in a fixed order, before the
// first page exists. Engine::create calls it inside its one-time process initialization, right after the
// platform strategies are installed. Every installer it calls is idempotent.
void composeEngine();

} // namespace Margen
