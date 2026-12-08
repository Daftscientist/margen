/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/CSSCalcTree.h>
#include <WebCore/CSSValueKeywords.h>
#include <WebCore/LayoutRange.h>
#include <WebCore/PositionTryOrder.h>
#include <WebCore/StyleResolutionSession.h>
#include <WebCore/Styleable.h>

namespace WebCore {
enum CSSPropertyID : uint16_t;
namespace Style {
class BuilderState;
struct BuilderPositionTryFallback;

using AnchorElements = StyleAnchorElements;
using AnchorPositionedState = StyleAnchorPositionedState;
using AnchorPositionedStates = StyleAnchorPositionedStates;

// One synchronous query, copied from the same layout generation. The ranges
// include grid/position-area and flipped-block adjustments; no renderer survives
// the query. A missing resolvedAnchor means the old missing-renderer branch.
struct AnchorEvaluationInputs {
    std::optional<StyleElementIdentity> resolvedAnchor;
    std::optional<WebCore::LayoutRect> anchorRect;
    std::optional<WebCore::WritingMode> containingBlockWritingMode;
    std::optional<WebCore::WritingMode> anchoredWritingMode;
    WebCore::LayoutRange containingRange;
    WebCore::LayoutRange anchorRange;
    bool isOpposing { false };
    bool startIsBefore { false };
    bool compensatesScroll { false };
};

class AnchorEvaluationContext {
public:
    virtual ~AnchorEvaluationContext() = default;
    virtual AnchorEvaluationInputs anchorInputs(const Styleable&, const Element&, std::optional<LogicalBoxAxis>) const = 0;
};

class AnchorPositionEvaluator {
public:
    using Side = Variant<CSSValueID, double>;
    static bool propertyAllowsAnchorFunction(CSSPropertyID);
    static std::optional<double> evaluate(BuilderState&, std::optional<ScopedName>, Side, const AnchorEvaluationContext&);
    static bool propertyAllowsAnchorSizeFunction(CSSPropertyID);
    static std::optional<double> evaluateSize(BuilderState&, std::optional<ScopedName>, std::optional<AnchorSizeDimension>, const AnchorEvaluationContext&);
    static void updateAnchorPositionedStateForDefaultAnchorAndPositionVisibility(Element&, const ComputedStyle&, AnchorPositionedStates&);
    static bool NODELETE isAnchorPositioned(const ComputedStyle&);
    static bool NODELETE isStyleTimeAnchorPositioned(const ComputedStyle&);
    static bool NODELETE isLayoutTimeAnchorPositioned(const ComputedStyle&);
    static CSSPropertyID resolvePositionTryFallbackProperty(CSSPropertyID, WritingMode, const BuilderPositionTryFallback&);
    static CSSValueID resolvePositionTryFallbackValueForSelfPosition(CSSPropertyID, CSSValueID, WritingMode, const BuilderPositionTryFallback&);
    static ScopedName defaultAnchorName(const ComputedStyle&);
    static bool isAnchor(const ComputedStyle&);
    static bool isImplicitAnchor(const ComputedStyle&);
    static const ScopedName& implicitAnchorElementName();
    static bool shouldResolveAnchorName(const ComputedStyle&, const ResolvedScopedName&);
private:
    static RefPtr<Element> findAnchorForAnchorFunctionAndAttemptResolution(BuilderState&, std::optional<ScopedName>);
};
} // namespace Style
} // namespace WebCore
