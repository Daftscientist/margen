/*
 * Copyright (C) 2006 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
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
 */

#pragma once

#include "LegacyRenderSVGResourceGradient.h"
#include "Gradient.h"
#include "LinearGradientAttributes.h"

namespace WebCore {

class SVGLinearGradientElement;

class LegacyRenderSVGResourceLinearGradient final : public LegacyRenderSVGResourceGradient {
    WTF_MAKE_TZONE_ALLOCATED(LegacyRenderSVGResourceLinearGradient);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(LegacyRenderSVGResourceLinearGradient);
public:
    LegacyRenderSVGResourceLinearGradient(SVGLinearGradientElement&, Style::ComputedStyle&&);
    virtual ~LegacyRenderSVGResourceLinearGradient();

    inline SVGLinearGradientElement& linearGradientElement() const;

    FloatPoint startPoint(const LinearGradientAttributes&) const;
    FloatPoint endPoint(const LinearGradientAttributes&) const;

private:
    RenderSVGResourceType resourceType() const final { return LinearGradientResourceType; }

    SVGUnitTypes::SVGUnitType gradientUnits() const final { return m_attributes.gradientUnits(); }
    AffineTransform gradientTransform() const final { return m_attributes.gradientTransform(); }
    bool collectGradientAttributes() final;
    Ref<Gradient> buildGradient(const Style::ComputedStyle&) const final;

    void gradientElement() const = delete;

    ASCIILiteral renderName() const final { return "RenderSVGResourceLinearGradient"_s; }

    LinearGradientAttributes m_attributes;

    // G5 S1B and S2B. The original bodies of the members above that LegacyRenderSVGResourceLinearGradient executes
    // through the typed paint families (rendering/stage/svg-res/SVGResourceStageClients.h). The members keep their
    // signatures and forward to the family; the bodies are defined in paint/g5/svg-res/ and called only by
    // IntegratedSVGResourcePaint (in the family files there).
    friend class IntegratedSVGResourcePaint;

    Ref<Gradient> buildGradientImplementation(const Style::ComputedStyle& style) const;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::LegacyRenderSVGResourceLinearGradient)
    static bool isType(const WebCore::LegacyRenderSVGResource& resource) { return resource.resourceType() == WebCore::LinearGradientResourceType; }
    static bool isType(const WebCore::LegacyRenderSVGResourceContainer& resource) { return resource.resourceType() == WebCore::LinearGradientResourceType; }
SPECIALIZE_TYPE_TRAITS_END()
