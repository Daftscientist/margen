/*
 * Copyright (C) 2013 Google Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *     * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *     * Neither the name of Google Inc. nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/CSSCalcTree.h>
#include <WebCore/CSSPrimitiveNumericUnits.h>
#include <optional>
#include <wtf/AbstractCanMakeCheckedPtr.h>
#include <wtf/AbstractRefCounted.h>

namespace WebCore {

class CSSToLengthConversionData;
class FloatSize;
namespace CSSCalc { struct EvaluationOptions; }
enum class CSSViewportUnitKind : uint8_t { Default, Small, Large, Dynamic };

class CSSResolutionContext : public AbstractCanMakeCheckedPtr {
public:
    virtual ~CSSResolutionContext() = default;
    // Discriminator for the style layer's checked downcast (Style::lengthResolutionContext): the style layer's
    // implementers all derive from Style::LengthResolutionContext, which overrides this.
    virtual bool isStyleLengthResolutionContext() const { return false; }
    virtual bool hasStyle() const = 0;
    virtual bool hasRootStyle() const = 0;
    virtual bool hasRenderView() const = 0;
    virtual bool hasContainerUnitElement() const = 0;
    virtual float usedZoom() const = 0;
    virtual bool evaluationTimeZoomEnabled() const = 0;
    virtual double resolveNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const = 0;
    // The canonical (px) value of a length, as calc() canonicalization needs it: every unit, including lh and the
    // container units, resolved with the complete length resolver and then divided by the used zoom, unless
    // font-size or evaluation-time zoom applies. This is not the font-only "unzoomed" computation.
    virtual double resolveCanonicalNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const = 0;
    virtual FloatSize viewportFactor(CSSViewportUnitKind) const = 0;
    virtual void setUsesContainerUnits() const = 0;
    // Preserve the early guards in random(), calc-mix() and anchor evaluation/simplification.
    virtual bool hasBuilderState() const = 0;
    virtual std::optional<unsigned> siblingCount() const = 0;
    virtual std::optional<unsigned> siblingIndex() const = 0;
    virtual double resolveCalcMixWeight(const CSSCalc::CalcMix::Item::Weight&) const = 0;
    virtual std::optional<double> randomBaseValue(const CSSCalc::Random::Sharing&) const = 0;
    // These evaluate only the anchor, leaving fallback evaluation to the caller.
    virtual std::optional<double> evaluateAnchor(const CSSCalc::Anchor&, const CSSCalc::EvaluationOptions&) const = 0;
    virtual std::optional<double> evaluateAnchorSize(const CSSCalc::AnchorSize&, const CSSCalc::EvaluationOptions&) const = 0;
    virtual void setCurrentPropertyInvalidAtComputedValueTime() const = 0;
};

// Ownership is separate from the checked context view. An owning implementer derives from
// both this interface and Style::LengthResolutionContext, avoiding a CSSResolutionContext diamond.
class RefCountedCSSResolutionContext : public AbstractRefCounted { };

} // namespace WebCore
