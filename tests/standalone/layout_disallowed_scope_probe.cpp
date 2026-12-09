// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// Assertion-enabled consumer of the lower header alone (G3 Z, PR #56 review M3): opens nested LayoutDisallowedScopes as
// HTMLTextFormControlElement::setInnerTextValue does. It links with nothing from rendering/, so the scope's assertion
// state has a definition in the lower layer. scripts/check-assertion-state.sh builds and runs it.
#include <cstdio>
#define ASSERT_ENABLED 1
#include "LayoutDisallowedScopeValues.h"

int main()
{
    using WebCore::LayoutDisallowedScope;
    if (!LayoutDisallowedScope::isLayoutAllowed())
        return 1;
    {
        LayoutDisallowedScope outer(LayoutDisallowedScope::Reason::ReentrancyAvoidance);
        if (LayoutDisallowedScope::isLayoutAllowed())
            return 2;
        {
            LayoutDisallowedScope inner(LayoutDisallowedScope::Reason::PerformanceOptimization);
            if (LayoutDisallowedScope::isLayoutAllowed())
                return 3;
        }
        if (LayoutDisallowedScope::isLayoutAllowed())
            return 4;
    }
    if (!LayoutDisallowedScope::isLayoutAllowed())
        return 5;
    std::puts("assertion-enabled LayoutDisallowedScope state: ok");
    return 0;
}
