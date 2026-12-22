// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StylePipelineUpdate.h"

#include "Document.h"
#include "StyleComputedStyle.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleResolutionResult.h"
#include "StyleUpdate.h"

namespace WebCore::StyleCompose {

void publishRootStyleChanges(Style::StyleInvalidationClient& client, const Style::Update& update)
{
    auto* initialContainingBlockUpdate = update.initialContainingBlockUpdate();
    if (!initialContainingBlockUpdate)
        return;

    Style::StyleRootStyleChanges changes;
    changes.initialContainingBlockUpdate = Style::ComputedStyle::clonePtr(*initialContainingBlockUpdate);
    client.publishRootStyleChanges(changes);
}

} // namespace WebCore::StyleCompose
