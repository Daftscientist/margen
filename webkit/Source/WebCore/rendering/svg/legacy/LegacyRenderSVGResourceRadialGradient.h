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
#include "RadialGradientAttributes.h"

namespace WebCore {

class SVGRadialGradientElement;

class LegacyRenderSVGResourceRadialGradient final : public LegacyRenderSVGResourceGradient {
    WTF_MAKE_TZONE_ALLOCATED(LegacyRenderSVGResourceRadialGradient);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(LegacyRenderSVGResourceRadialGradient);
public:
    LegacyRenderSVGResourceRadialGradient(SVGRadialGradientElement&, Style::ComputedStyle&&);
    virtual ~LegacyRenderSVGResourceRadialGradient();

    inline SVGRadialGradientElement& radialGradientElement() const;

    FloatPoint centerPoint(const RadialGradientAttributes&) const;
    FloatPoint focalPoint(const RadialGradientAttributes&) const;
    float radius(const RadialGradientAttributes&) const;
    float focalRadius(const RadialGradientAttributes&) const;

private:
    RenderSVGResourceType resourceType() const final { return RadialGradientResourceType; }

    SVGUnitTypes::SVGUnitType gradientUnits() const final { return m_attributes.gradientUnits(); }
    AffineTransform gradientTransform() const final { return m_attributes.gradientTransform(); }
    Ref<Gradient> buildGradient(const Style::ComputedStyle&) const final;

    void gradientElement() const = delete;

    ASCIILiteral renderName() const final { return "RenderSVGResourceRadialGradient"_s; }
    bool collectGradientAttributes() final;

    RadialGradientAttributes m_attributes;

    // G5 S1B and S2B. The original bodies of the members above that LegacyRenderSVGResourceRadialGradient executes
    // through the typed paint families (rendering/stage/svg-res/SVGResourceStageClients.h). The members keep their
    // signatures and forward to the family; the bodies are defined in paint/g5/svg-res/ and called only by
    // IntegratedSVGResourcePaint (in the family files there).
    friend class IntegratedSVGResourcePaint;

    Ref<Gradient> buildGradientImplementation(const Style::ComputedStyle& style) const;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::LegacyRenderSVGResourceRadialGradient)
    static bool isType(const WebCore::LegacyRenderSVGResource& resource) { return resource.resourceType() == WebCore::RadialGradientResourceType; }
    static bool isType(const WebCore::LegacyRenderSVGResourceContainer& resource) { return resource.resourceType() == WebCore::RadialGradientResourceType; }
SPECIALIZE_TYPE_TRAITS_END()
