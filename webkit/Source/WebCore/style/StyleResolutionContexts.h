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
#include <WebCore/ScopedName.h>
#include <WebCore/StylePrimitiveNumericTypes+Rounding.h>
#include <WebCore/StyleRenderInputs.h>
#include <optional>
#include <wtf/CheckedPtr.h>
#include <wtf/Noncopyable.h>
#include <wtf/Nonmovable.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>
#include <wtf/Variant.h>
#include <wtf/WeakPtr.h>

namespace WebCore {
class Document;
class Element;
class FontCascade;
class WeakPtrImplWithEventTargetData;
namespace Style {
class BuilderState;
class ComputedStyle;
struct StyleResolutionSession;
} // namespace Style

namespace CSSCalc {
// Resolves a random() <random-value-sharing> to its base value in [0, 1] against the builder state. The one copy of
// this logic: random()'s evaluation (through the context) and random-item()'s substitution-time resolution share it.
// Defined in style/calc/StyleCalculationTree+Conversion.cpp.
std::optional<double> resolveRandomBaseValue(const Random::Sharing&, Style::BuilderState&);
} // namespace CSSCalc

namespace Style {

// G4 P2 (D1/D2/D4), P11b: the length-resolution contexts and the media/container/if() query evaluators read their view,
// container and anchor facts from a StyleRenderFactsProvider: the resolution session's when the context belongs to a style
// pass (BuilderResolutionContext: BuilderState::session()), otherwise the document's services (documentStyleServices).
// There is no process-wide provider; a document without live services answers exactly what the old code computed when
// document.renderView() / element.renderer() was null: no view, no box, unresolved anchors.

// The CheckedPtr count lives in each concrete subclass: heap-allocated contexts carry their own
// (StyleResolutionContext), and the builder context, which is embedded in its BuilderState,
// shares the count of that heap-allocated BuilderState.
// adjustForAbsoluteZoom(int, style) with the style's used zoom already read: the evaluators receive the zoom as a fact.
inline int adjustForAbsoluteZoomFactor(int value, double zoomFactor)
{
    if (zoomFactor == 1)
        return value;
    // Needed because resolveAsLength<int> truncates (rather than rounds) when scaling up.
    if (zoomFactor > 1) {
        if (value < 0)
            value--;
        else
            value++;
    }

    return roundForImpreciseConversion<int>(value / zoomFactor);
}

class LengthResolutionContext : public CSSResolutionContext {
public:
    virtual const ComputedStyle* style() const = 0;
    virtual const ComputedStyle* rootStyle() const = 0;
    virtual const ComputedStyle* parentStyle() const = 0;
    // The document whose view supplies the viewport facts (StyleRenderFactsProvider::viewportInputs), or nullptr when the
    // old code would have had no render view to read.
    virtual const Document* viewportDocument() const = 0;
    virtual const Element* elementForContainerUnitResolution() const = 0;
    virtual BuilderState* styleBuilderState() const { return nullptr; }
    // The resolution session of the style pass this context belongs to (null outside tree resolution).
    virtual const StyleResolutionSession* resolutionSession() const { return nullptr; }
    const FontCascade& fontCascadeForFontUnits(const CSSToLengthConversionData&) const;

    bool isStyleLengthResolutionContext() const final { return true; }
    bool hasStyle() const final { return style(); }
    bool hasRootStyle() const final { return rootStyle(); }
    bool hasRenderView() const final;
    // The view facts, read when asked; empty (no active view) without a viewport document.
    StyleViewportInputs viewportInputs() const;
    bool hasContainerUnitElement() const final { return elementForContainerUnitResolution(); }
    float usedZoom() const final;
    bool evaluationTimeZoomEnabled() const final;
    double resolveNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const final;
    double resolveCanonicalNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const final;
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

// The one checked downcast of a conversion data's context: every context a style-layer conversion data carries is a
// LengthResolutionContext (null for default-constructed data).
inline const LengthResolutionContext* lengthResolutionContext(const CSSToLengthConversionData& conversionData)
{
    auto* context = conversionData.context();
    if (!context)
        return nullptr;
    ASSERT(context->isStyleLengthResolutionContext());
    return static_cast<const LengthResolutionContext*>(context);
}

class StyleResolutionContext : public LengthResolutionContext, public CanMakeCheckedPtr<StyleResolutionContext> {
    WTF_MAKE_TZONE_ALLOCATED(StyleResolutionContext);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(StyleResolutionContext);
public:
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<StyleResolutionContext>);
    StyleResolutionContext(const ComputedStyle&, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const Document* viewportDocument, const Element* = nullptr);
    ~StyleResolutionContext();
    const ComputedStyle* style() const final { return m_style; }
    const ComputedStyle* rootStyle() const final { return m_rootStyle; }
    const ComputedStyle* parentStyle() const final { return m_parentStyle; }
    const Document* viewportDocument() const final;
    const Element* elementForContainerUnitResolution() const final { return m_element.get(); }
private:
    const ComputedStyle* m_style;
    const ComputedStyle* m_rootStyle;
    const ComputedStyle* m_parentStyle;
    WeakPtr<const Document, WeakPtrImplWithEventTargetData> m_viewportDocument;
    RefPtr<const Element> m_element;
};

// Exists only as the BuilderState::m_resolutionContext member. A by-value member cannot carry its
// own CanMakeCheckedPtr (its destructor accepts only objects freed through the checked delete), so
// CheckedPtrs to this context count against the owning BuilderState, which Builder heap-allocates
// with WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR. A pointer outliving the builder therefore keeps the
// whole BuilderState, this context included, as a zeroed zombie, as CheckedPtr<BuilderState> did.
class BuilderResolutionContext final : public LengthResolutionContext {
    WTF_MAKE_NONCOPYABLE(BuilderResolutionContext);
    WTF_MAKE_NONMOVABLE(BuilderResolutionContext);
public:
    ~BuilderResolutionContext();
    uint32_t checkedPtrCount() const final;
    uint32_t checkedPtrCountWithoutThreadCheck() const final;
    void incrementCheckedPtrCount() const final;
    void decrementCheckedPtrCount() const final;
    void setDidBeginCheckedPtrDeletion() final;
    const ComputedStyle* style() const final;
    const ComputedStyle* rootStyle() const final { return m_rootStyle; }
    const ComputedStyle* parentStyle() const final { return m_parentStyle; }
    const Document* viewportDocument() const final;
    const Element* elementForContainerUnitResolution() const final { return m_element.get(); }
    BuilderState* styleBuilderState() const final { return &m_builderState; }
    const StyleResolutionSession* resolutionSession() const final;
private:
    friend class BuilderState;
    explicit BuilderResolutionContext(BuilderState&);

    BuilderState& m_builderState;
    const ComputedStyle* m_rootStyle;
    const ComputedStyle* m_parentStyle;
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
    ElementResolutionContext(Element&, const ComputedStyle&, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const Document* viewportDocument);
    // The element is retained for every conversion-data copy; it is not used for container units here.
    RefPtr<const Element> m_elementOwner;
};

// These factories retain the context for every conversion-data copy. The styles remain borrowed, as in the original
// construction path; the viewport and container facts are read lazily from the style pass's render facts, and the viewport
// document (nullptr: no render view, so viewport units resolve as they did without one) is held weakly.
CSSToLengthConversionData conversionDataForStyle(const ComputedStyle&, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const Document* viewportDocument, const Element* = nullptr, CSS::RangeZoomOptions = CSS::RangeZoomOptions::Default);

// Non-owning variant of conversionDataForStyle for callers that use the data only while they hold this object (the
// context lives here and the data views it; the data and its copies must not escape). No allocation, no ref counting.
class LocalConversionData {
    WTF_MAKE_NONCOPYABLE(LocalConversionData);
    WTF_MAKE_NONMOVABLE(LocalConversionData);
public:
    LocalConversionData(const ComputedStyle&, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const Document* viewportDocument, const Element* = nullptr, CSS::RangeZoomOptions = CSS::RangeZoomOptions::Default);
    const CSSToLengthConversionData& get() const LIFETIME_BOUND { return m_data; }
private:
    // StyleResolutionContext accepts only objects freed through the checked delete (assert builds trap a stack or member
    // instance). This one lives inside LocalConversionData: it marks its own deletion and requires that no checked pointer
    // (a conversion-data copy that escaped) is left pointing at it.
    class LocalContext final : public StyleResolutionContext {
    public:
        using StyleResolutionContext::StyleResolutionContext;
        ~LocalContext();
    };

    LocalContext m_context;
    CSSToLengthConversionData m_data;
};

std::optional<CSSToLengthConversionData> tryCreateConversionDataForNonStyleBuildingResolution(Element&);
std::optional<CSSToLengthConversionData> tryCreateConversionDataForNonStyleBuildingResolution(Element*);
CSSToLengthConversionData conversionDataForLetterSpacing(BuilderState&);
CSSToLengthConversionData conversionDataForWordSpacing(BuilderState&);

} // namespace Style
} // namespace WebCore
