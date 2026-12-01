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

#include <WebCore/CSSResolutionContext.h>
#include <WebCore/CSSToLengthConversionData.h>
#include <wtf/CheckedPtr.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>

namespace WebCore {
class Element;
class FontCascade;
class RenderView;
namespace Style {
class BuilderState;
class ComputedStyle;

class LengthResolutionContext : public CSSResolutionContext, public CanMakeCheckedPtr<LengthResolutionContext> {
    WTF_MAKE_TZONE_ALLOCATED(LengthResolutionContext);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(LengthResolutionContext);
public:
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<LengthResolutionContext>);
    virtual const ComputedStyle* style() const = 0;
    virtual const ComputedStyle* rootStyle() const = 0;
    virtual const ComputedStyle* parentStyle() const = 0;
    virtual const RenderView* renderView() const = 0;
    virtual const Element* elementForContainerUnitResolution() const = 0;
    virtual BuilderState* styleBuilderState() const { return nullptr; }
    const FontCascade& fontCascadeForFontUnits(const CSSToLengthConversionData&) const;

    bool hasStyle() const final { return style(); }
    bool hasRootStyle() const final { return rootStyle(); }
    bool hasRenderView() const final { return renderView(); }
    bool hasContainerUnitElement() const final { return elementForContainerUnitResolution(); }
    float usedZoom() const final;
    bool evaluationTimeZoomEnabled() const final;
    double resolveNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const final;
    double resolveUnzoomedNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const final;
    FloatSize viewportFactor(CSSViewportUnitKind) const final;
    void setUsesContainerUnits() const final;
    bool hasBuilderState() const final;
    std::optional<unsigned> siblingCount() const final;
    std::optional<unsigned> siblingIndex() const final;
    double resolveCalcMixWeight(const CSSCalc::CalcMix::Item::Weight&) const final;
    std::optional<double> randomBaseValue(const CSSCalc::Random::Sharing&) const final;
    std::optional<double> evaluateAnchor(const CSSCalc::Anchor&, const CSSCalc::EvaluationOptions&) const final;
    std::optional<double> evaluateAnchorSize(const CSSCalc::AnchorSize&, const CSSCalc::EvaluationOptions&) const final;
    void setCurrentPropertyInvalidAtComputedValueTime() const final;
};

class StyleResolutionContext : public LengthResolutionContext {
public:
    StyleResolutionContext(const ComputedStyle&, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const RenderView*, const Element* = nullptr);
    ~StyleResolutionContext();
    const ComputedStyle* style() const final { return m_style; }
    const ComputedStyle* rootStyle() const final { return m_rootStyle; }
    const ComputedStyle* parentStyle() const final { return m_parentStyle; }
    const RenderView* renderView() const final { return m_renderView; }
    const Element* elementForContainerUnitResolution() const final { return m_element.get(); }
private:
    const ComputedStyle* m_style;
    const ComputedStyle* m_rootStyle;
    const ComputedStyle* m_parentStyle;
    const RenderView* m_renderView;
    RefPtr<const Element> m_element;
};

class BuilderResolutionContext final : public LengthResolutionContext {
public:
    explicit BuilderResolutionContext(BuilderState&);
    ~BuilderResolutionContext();
    const ComputedStyle* style() const final;
    const ComputedStyle* rootStyle() const final { return m_rootStyle; }
    const ComputedStyle* parentStyle() const final { return m_parentStyle; }
    const RenderView* renderView() const final { return m_renderView; }
    const Element* elementForContainerUnitResolution() const final { return m_element.get(); }
    BuilderState* styleBuilderState() const final { return &m_builderState; }
private:
    BuilderState& m_builderState;
    const ComputedStyle* m_rootStyle;
    const ComputedStyle* m_parentStyle;
    const RenderView* m_renderView;
    RefPtr<const Element> m_element;
};

class ElementResolutionContext final : public StyleResolutionContext, public RefCountedCSSResolutionContext, public RefCounted<ElementResolutionContext> {
    WTF_MAKE_TZONE_ALLOCATED(ElementResolutionContext);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(ElementResolutionContext);
public:
    static RefPtr<ElementResolutionContext> tryCreate(Element&);
    static RefPtr<ElementResolutionContext> tryCreate(Element*);
    ~ElementResolutionContext();
    void ref() const final { RefCounted<ElementResolutionContext>::ref(); }
    void deref() const final { RefCounted<ElementResolutionContext>::deref(); }
private:
    ElementResolutionContext(Element&, const ComputedStyle&, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const RenderView*);
    // The element is retained for every conversion-data copy; it is not used for container units here.
    RefPtr<const Element> m_elementOwner;
};

// These factories retain the context for every conversion-data copy. The styles and renderer
// remain borrowed, as in the original construction path; their facts are read lazily.
CSSToLengthConversionData conversionDataForStyle(const ComputedStyle&, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const RenderView*, const Element* = nullptr, CSS::RangeZoomOptions = CSS::RangeZoomOptions::Default);
std::optional<CSSToLengthConversionData> tryCreateConversionDataForNonStyleBuildingResolution(Element&);
std::optional<CSSToLengthConversionData> tryCreateConversionDataForNonStyleBuildingResolution(Element*);
CSSToLengthConversionData conversionDataForLetterSpacing(BuilderState&);
CSSToLengthConversionData conversionDataForWordSpacing(BuilderState&);

} // namespace Style
} // namespace WebCore
