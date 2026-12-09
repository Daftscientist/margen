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
} // namespace Style

namespace CSSCalc {
// Resolves a random() <random-value-sharing> to its base value in [0, 1] against the builder state. The one copy of
// this logic: random()'s evaluation (through the context) and random-item()'s substitution-time resolution share it.
// Defined in style/calc/StyleCalculationTree+Conversion.cpp.
std::optional<double> resolveRandomBaseValue(const Random::Sharing&, Style::BuilderState&);
} // namespace CSSCalc

namespace Style {

// G4 P2 (D1/D2/D4): everything the length-resolution contexts and the media/container/if() query evaluators read from
// the box tree, as copied facts and one synchronous action. The integrated implementation lives in
// rendering/style-inputs/StyleQueryFactsAdapter and is installed by initializeG4StyleServices(). Until one is
// installed, and in a renderer-free cssstyle session, the detached services answer exactly what the old code computed
// when document.renderView() / element.renderer() was null: no view, no box, unresolved anchors. Never leave the
// detached services installed over a living render tree.
//
// The viewport answers extend Style::ResolverRenderServices::viewportInputs (G4 P1), which the live implementation
// calls; this interface adds only what that producer leaves out. Facts are copied values; no renderer pointer
// crosses it. Each call reads the live state when it is asked, as the inline reads it replaces did.
struct QueryBoxStyles {
    // renderer->style() and renderer->parent()->style(), borrowed until the next style or layout change. style is
    // null when the element has no renderer; parentStyle is null when its renderer has no parent.
    const ComputedStyle* style { nullptr };
    const ComputedStyle* parentStyle { nullptr };
};

class QueryFactsServices {
public:
    virtual ~QueryFactsServices() = default;

    // The document-wide view facts: hasActiveRenderView mirrors document.renderView(); the four viewport sizes are
    // nullopt without one (a real zero-sized viewport is a present size of zero); pageZoomFactor is the page zoom the
    // view applies; renderViewStyle is the initial containing block style whose zoom the media features unzoom by.
    virtual StyleViewportInputs viewportInputs(const Document&) const = 0;

    // The principal-box facts of an element asked as a query container or container-unit candidate.
    //   hasRenderer:  the element has a renderer (any box kind); writingMode is that renderer's own.
    //   box facts:    contentBoxSize, contentBoxLogicalWidth/Height, hasParent and hasEligibleContainmentForSizeQuery
    //                 are set only when the renderer is a box; a non-box renderer leaves contentBoxSize unset, which
    //                 size features evaluate as Unknown. A laid-out zero-sized box is a present size of zero.
    //   absoluteZoom: renderer->style().usedZoom().
    virtual ContainerQueryFacts containerFacts(const Element&) const = 0;

    // Styles of the element's own renderer and of its parent renderer.
    virtual QueryBoxStyles boxStyles(const Element&) const = 0;

    // media transform-3d: whether the view's compositor can render 3D transforms. Asked only when that feature is
    // evaluated (the compositor is created on first use).
    virtual bool canRender3DTransforms(const Document&) const = 0;

    // anchor() and anchor-size() in a length. The live implementation reads the anchored and anchor boxes
    // synchronously; the detached one supplies absent anchor inputs to the lower evaluator.
    virtual std::optional<double> evaluateAnchor(BuilderState&, std::optional<ScopedName>, Variant<CSSValueID, double> side) const = 0;
    virtual std::optional<double> evaluateAnchorSize(BuilderState&, std::optional<ScopedName>, std::optional<AnchorSizeDimension>) const = 0;
};

// The installed services, or the detached ones while none is installed.
WEBCORE_EXPORT const QueryFactsServices& queryFactsServices();
// Installs services (nullptr: back to the detached ones) and returns the previously installed ones, so a caller can
// bracket a scope with a decorator. The installed object must outlive every resolution that can run while installed.
WEBCORE_EXPORT const QueryFactsServices* setQueryFactsServices(const QueryFactsServices*);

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
    // The document whose view supplies the viewport facts (QueryFactsServices::viewportInputs), or nullptr when the
    // old code would have had no render view to read.
    virtual const Document* viewportDocument() const = 0;
    virtual const Element* elementForContainerUnitResolution() const = 0;
    virtual BuilderState* styleBuilderState() const { return nullptr; }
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
// construction path; the viewport and container facts are read lazily from the QueryFactsServices, and the viewport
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
