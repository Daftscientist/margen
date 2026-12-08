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

#include "config.h"

#include "StyleResolutionContexts.h"

#include "CSSCalcTree+Evaluation.h"
#include "CSSCalcRandomCachingKey.h"
#include "CSSToLengthConversionData.h"
#include "ContainerNodeInlines.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "FloatSize.h"
#include "RenderObjectDocument.h" // FIXME(G4 P2): the transitional RenderView forms leave with the caller handoff
#include "RenderView.h"
#include "AnchorPositionEvaluator.h"
#include "StyleBuilderState.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleLengthResolution.h"
#include "StyleLetterSpacing.h"
#include "StyleWordSpacing.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "ScopedName.h"

#include <wtf/NeverDestroyed.h>

namespace WebCore {
namespace Style {

WTF_MAKE_TZONE_ALLOCATED_IMPL(StyleResolutionContext);
WTF_MAKE_TZONE_ALLOCATED_IMPL(ElementResolutionContext);

namespace {

// A renderer-free anchor query: the lower evaluator's missing-renderer branch, as before the live context existed.
class DetachedAnchorEvaluationContext final : public AnchorEvaluationContext {
public:
    AnchorEvaluationInputs anchorInputs(const Styleable&, const Element&, std::optional<LogicalBoxAxis>) const final { return { }; }
};

// Real absence semantics: every answer is what the old inline reads computed with no render view and no renderer.
class DetachedQueryFactsServices final : public QueryFactsServices {
public:
    StyleViewportInputs viewportInputs(const Document&) const final { return { }; }
    ContainerQueryFacts containerFacts(const Element&) const final { return { }; }
    QueryBoxStyles boxStyles(const Element&) const final { return { }; }
    bool canRender3DTransforms(const Document&) const final { return false; }
    std::optional<double> evaluateAnchor(BuilderState& state, std::optional<ScopedName> name, Variant<CSSValueID, double> side) const final
    {
        return AnchorPositionEvaluator::evaluate(state, WTF::move(name), WTF::move(side), DetachedAnchorEvaluationContext { });
    }
    std::optional<double> evaluateAnchorSize(BuilderState& state, std::optional<ScopedName> name, std::optional<AnchorSizeDimension> dimension) const final
    {
        return AnchorPositionEvaluator::evaluateSize(state, WTF::move(name), dimension, DetachedAnchorEvaluationContext { });
    }
};

const QueryFactsServices* installedQueryFactsServices;

} // namespace

const QueryFactsServices& queryFactsServices()
{
    if (installedQueryFactsServices)
        return *installedQueryFactsServices;
    static NeverDestroyed<DetachedQueryFactsServices> detached;
    return detached.get();
}

const QueryFactsServices* setQueryFactsServices(const QueryFactsServices* services)
{
    return std::exchange(installedQueryFactsServices, services);
}

float LengthResolutionContext::usedZoom() const
{
    return style() ? style()->usedZoom() : 1.f;
}

bool LengthResolutionContext::evaluationTimeZoomEnabled() const
{
    ASSERT(style());
    return style()->evaluationTimeZoomEnabled();
}

const FontCascade& LengthResolutionContext::fontCascadeForFontUnits(const CSSToLengthConversionData& conversionData) const
{
    if (conversionData.computingFontSize()) {
        ASSERT(parentStyle());
        return parentStyle()->fontCascade();
    }
    ASSERT(style());
    return style()->fontCascade();
}

double LengthResolutionContext::resolveUnzoomedNonCalcLength(double value, CSS::LengthUnit unit, const CSSToLengthConversionData& conversionData) const
{
    // Canonicalization uses the complete length resolver, including line-height and
    // container units, then applies its existing font-size and evaluation-time zoom rules.
    return computeCanonicalNonCalcLengthDouble(value, unit, conversionData);
}

StyleViewportInputs LengthResolutionContext::viewportInputs() const
{
    if (auto* document = viewportDocument())
        return queryFactsServices().viewportInputs(*document);
    return { };
}

bool LengthResolutionContext::hasRenderView() const
{
    return viewportInputs().hasActiveRenderView;
}

FloatSize LengthResolutionContext::viewportFactor(CSSViewportUnitKind kind) const
{
    // Flagged before the missing-view test, as before: a document without a view still depends on its viewport.
    if (auto* builderState = styleBuilderState())
        builderState->setUsesViewportUnits();

    auto viewport = viewportInputs();
    if (!viewport.hasActiveRenderView)
        return { };

    switch (kind) {
    case CSSViewportUnitKind::Default:
        return viewport.defaultViewportSize.value_or(FloatSize { }) / 100.0;
    case CSSViewportUnitKind::Small:
        return viewport.smallViewportSize.value_or(FloatSize { }) / 100.0;
    case CSSViewportUnitKind::Large:
        return viewport.largeViewportSize.value_or(FloatSize { }) / 100.0;
    case CSSViewportUnitKind::Dynamic:
        return viewport.dynamicViewportSize.value_or(FloatSize { }) / 100.0;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

void LengthResolutionContext::setUsesContainerUnits() const
{
    if (auto* builderState = styleBuilderState())
        builderState->setIsContainerDependent();
}

bool LengthResolutionContext::hasBuilderState() const
{
    return styleBuilderState();
}

std::optional<unsigned> LengthResolutionContext::siblingCount() const
{
    if (!styleBuilderState())
        return { };
    if (!styleBuilderState()->element())
        return { };
    return protect(styleBuilderState())->siblingCount();
}

std::optional<unsigned> LengthResolutionContext::siblingIndex() const
{
    if (!styleBuilderState())
        return { };
    if (!styleBuilderState()->element())
        return { };
    return protect(styleBuilderState())->siblingIndex();
}

double LengthResolutionContext::resolveCalcMixWeight(const CSSCalc::CalcMix::Item::Weight& weight) const
{
    return Style::toStyle(weight, *protect(styleBuilderState())).value;
}

std::optional<double> LengthResolutionContext::randomBaseValue(const CSSCalc::Random::Sharing& sharing) const
{
    if (!styleBuilderState())
        return { };
    CheckedPtr builderState = styleBuilderState();
    using CSSCalc::Random;
    return WTF::switchOn(sharing,
        [&](const Random::SharingOptions& sharingOptions) -> std::optional<double> {
            if (sharingOptions.elementScoped.has_value() && !builderState->element())
                return { };

            return WTF::switchOn(sharingOptions.identifier,
                [&](const Random::SharingOptions::Auto& autoValue) {
                    return builderState->lookupCSSRandomBaseValue(autoValue, sharingOptions.elementScoped);
                },
                [&](const CSS::CustomIdent& customIdent) {
                    return builderState->lookupCSSRandomBaseValue(Style::toStyle(customIdent, *builderState), sharingOptions.elementScoped);
                }
            );
        },
        [&](const Random::SharingFixed& sharingFixed) -> std::optional<double> {
            return Style::toStyle(sharingFixed.value, *builderState).value;
        }
    );
}

std::optional<double> LengthResolutionContext::evaluateAnchor(const CSSCalc::Anchor& anchor, const CSSCalc::EvaluationOptions& options) const
{
    if (!styleBuilderState())
        return { };
    CheckedPtr builderState = styleBuilderState();
    using CSSCalc::Child;
    auto side = WTF::switchOn(anchor.side,
        [&](const Child& percentage) -> Style::AnchorPositionEvaluator::Side {
            return CSSCalc::evaluateDouble(percentage, options).value_or(0) / 100;
        },
        [&](CSSValueID sideID) -> Style::AnchorPositionEvaluator::Side {
            return sideID;
        }
    );

    std::optional<Style::ScopedName> anchorScopedName;
    if (anchor.elementName) {
        anchorScopedName = Style::ScopedName {
            .name = Style::toStyle(*anchor.elementName, *builderState).value,
            .scopeOrdinal = builderState->styleScopeOrdinal()
        };
    }

    return queryFactsServices().evaluateAnchor(*builderState, anchorScopedName, side);
}

std::optional<double> LengthResolutionContext::evaluateAnchorSize(const CSSCalc::AnchorSize& anchorSize, const CSSCalc::EvaluationOptions&) const
{
    if (!styleBuilderState())
        return { };
    CheckedPtr builderState = styleBuilderState();
    std::optional<Style::ScopedName> anchorSizeScopedName;
    if (anchorSize.elementName) {
        anchorSizeScopedName = Style::ScopedName {
            .name = Style::toStyle(*anchorSize.elementName, *builderState).value,
            .scopeOrdinal = builderState->styleScopeOrdinal()
        };
    }
    return queryFactsServices().evaluateAnchorSize(*builderState, anchorSizeScopedName, anchorSize.dimension);
}

void LengthResolutionContext::setCurrentPropertyInvalidAtComputedValueTime() const
{
    if (auto* builderState = styleBuilderState())
        builderState->setCurrentPropertyInvalidAtComputedValueTime();
}

StyleResolutionContext::StyleResolutionContext(const ComputedStyle& style, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const Document* viewportDocument, const Element* element)
    : m_style(&style)
    , m_rootStyle(rootStyle)
    , m_parentStyle(parentStyle)
    , m_viewportDocument(viewportDocument)
    , m_element(element)
{
}

StyleResolutionContext::~StyleResolutionContext() = default;

const Document* StyleResolutionContext::viewportDocument() const
{
    return m_viewportDocument.get();
}

BuilderResolutionContext::BuilderResolutionContext(BuilderState& builderState)
    : m_builderState(builderState)
    , m_rootStyle(builderState.rootElementRenderStyle())
    , m_parentStyle(&builderState.parentRenderStyle())
    , m_element(builderState.element())
{
}

// FIXME: Only rely on the render view for style resolution if we have an active LocalFrameView.
const Document* BuilderResolutionContext::viewportDocument() const
{
    auto& document = m_builderState.document();
    if (document.frameView()) [[likely]]
        return &document;
    return nullptr;
}

BuilderResolutionContext::~BuilderResolutionContext() = default;

uint32_t BuilderResolutionContext::checkedPtrCount() const { return m_builderState.checkedPtrCount(); }
uint32_t BuilderResolutionContext::checkedPtrCountWithoutThreadCheck() const { return m_builderState.checkedPtrCountWithoutThreadCheck(); }
void BuilderResolutionContext::incrementCheckedPtrCount() const { m_builderState.incrementCheckedPtrCount(); }
void BuilderResolutionContext::decrementCheckedPtrCount() const { m_builderState.decrementCheckedPtrCount(); }

void BuilderResolutionContext::setDidBeginCheckedPtrDeletion()
{
    // Only reachable through a checked delete of this object, and it is never deleted on its own:
    // BuilderState's checked delete covers it.
    RELEASE_ASSERT_NOT_REACHED();
}
const ComputedStyle* BuilderResolutionContext::style() const { return &m_builderState.style(); }

ElementResolutionContext::ElementResolutionContext(Element& element, const ComputedStyle& style, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const Document* viewportDocument)
    : StyleResolutionContext(style, rootStyle, parentStyle, viewportDocument)
    , m_elementOwner(element)
{
}

ElementResolutionContext::~ElementResolutionContext() = default;

RefPtr<ElementResolutionContext> ElementResolutionContext::tryCreate(Element& element)
{
    auto& services = queryFactsServices();
    auto styles = services.boxStyles(element);
    if (!styles.style)
        return nullptr;
    Ref document = element.document();
    CheckedPtr documentElement = document->documentElement();
    if (!documentElement)
        return nullptr;

    // FIXME: Investigate container query units
    return adoptRef(*new ElementResolutionContext(element,
        *styles.style,
        services.boxStyles(*documentElement).style,
        styles.parentStyle,
        document.ptr()));
}

RefPtr<ElementResolutionContext> ElementResolutionContext::tryCreate(Element* element)
{
    if (!element)
        return nullptr;
    return tryCreate(*element);
}

class OwnedStyleResolutionContext final : public StyleResolutionContext, public RefCountedCSSResolutionContext, public RefCounted<OwnedStyleResolutionContext> {
    WTF_MAKE_TZONE_ALLOCATED(OwnedStyleResolutionContext);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(OwnedStyleResolutionContext);
public:
    using StyleResolutionContext::StyleResolutionContext;
    void ref() const final { RefCounted<OwnedStyleResolutionContext>::ref(); }
    void deref() const final { RefCounted<OwnedStyleResolutionContext>::deref(); }
};

WTF_MAKE_TZONE_ALLOCATED_IMPL(OwnedStyleResolutionContext);

CSSToLengthConversionData conversionDataForStyle(const ComputedStyle& style, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const Document* viewportDocument, const Element* element, CSS::RangeZoomOptions rangeZoomOption)
{
    auto context = adoptRef(*new OwnedStyleResolutionContext(style, rootStyle, parentStyle, viewportDocument, element));
    return CSSToLengthConversionData { context.get(), Ref<const RefCountedCSSResolutionContext> { context.get() }, 1.f, rangeZoomOption };
}

CSSToLengthConversionData conversionDataForStyle(const ComputedStyle& style, const ComputedStyle* rootStyle, const ComputedStyle* parentStyle, const RenderView* renderView, const Element* element, CSS::RangeZoomOptions rangeZoomOption)
{
    return conversionDataForStyle(style, rootStyle, parentStyle, renderView ? &renderView->document() : nullptr, element, rangeZoomOption);
}

std::optional<CSSToLengthConversionData> tryCreateConversionDataForNonStyleBuildingResolution(Element& element)
{
    auto context = ElementResolutionContext::tryCreate(element);
    if (!context)
        return std::nullopt;
    return CSSToLengthConversionData { *context, Ref<const RefCountedCSSResolutionContext> { *context }, 1.f };
}

std::optional<CSSToLengthConversionData> tryCreateConversionDataForNonStyleBuildingResolution(Element* element)
{
    if (!element)
        return std::nullopt;
    return tryCreateConversionDataForNonStyleBuildingResolution(*element);
}

CSSToLengthConversionData conversionDataForLetterSpacing(BuilderState& state)
{
    if (state.useSVGZoomRulesForLength())
        return state.cssToLengthConversionData().copyWithAdjustedZoom(1.0f);
    auto zoom = state.zoomWithTextZoomFactor();
    if (zoom == state.cssToLengthConversionData().zoom())
        return state.cssToLengthConversionData();
    return state.cssToLengthConversionData().copyWithAdjustedZoom(zoom, LetterSpacing::range.zoomOptions);
}

CSSToLengthConversionData conversionDataForWordSpacing(BuilderState& state)
{
    if (state.useSVGZoomRulesForLength())
        return state.cssToLengthConversionData().copyWithAdjustedZoom(1.0f);
    auto zoom = state.zoomWithTextZoomFactor();
    if (zoom == state.cssToLengthConversionData().zoom())
        return state.cssToLengthConversionData();
    return state.cssToLengthConversionData().copyWithAdjustedZoom(zoom, WordSpacing::range.zoomOptions);
}

} // namespace Style

} // namespace WebCore
