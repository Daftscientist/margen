// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

namespace WebCore::StyleCompose {

// Explicit, idempotent G4 bootstrap; G7 keeps this call in the composition root.
void initializeScopeInvalidationServices();

} // namespace WebCore::StyleCompose
