// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "Quirks.h"
#include "KeyframeEffect.h"
#include "Styleable.h"
#include "Element.h"

namespace WebCore {
bool Quirks::shouldPreventKeyframeEffectAcceleration(const KeyframeEffect& effect) const
{
    if (!needsQuirks() || !m_quirksData.isEA)
        return false;

    auto target = effect.targetStyleable();
    return target && target->element.localName() == "ea-network-nav"_s;
}
}
