/*
 * Copyright (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2004-2026 Apple Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#pragma once

#include "StyleResolvedKeyframes.h"

namespace WebCore {

class KeyframeEffect;

// The keyframes of a keyframe effect. Everything except filling in implicit keyframes is style data and lives in
// Style::ResolvedKeyframes (style/StyleResolvedKeyframes.h), which style resolution fills without the animation runtime.
class BlendingKeyframes final : public Style::ResolvedKeyframes {
public:
    using ResolvedKeyframes::ResolvedKeyframes;

    // Adds the implicit 0% and 100% keyframes (and the implicit properties of existing ones) from the effect's target,
    // animation type and underlying style.
    void fillImplicitKeyframes(const KeyframeEffect&, const Style::ComputedStyle& elementStyle);
};

} // namespace WebCore
