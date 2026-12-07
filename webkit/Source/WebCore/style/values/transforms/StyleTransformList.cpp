/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleTransformList.h"

#include "LayoutSize.h"
#include "StyleMatrix3DTransformFunction.h"
#include "TransformationMatrix.h"

namespace WebCore {
namespace Style {

void TransformList::apply(TransformationMatrix& matrix, const FloatSize& size, ZoomFactor zoom, unsigned start) const
{
    for (unsigned i = start; i < m_value.size(); ++i)
        m_value[i]->apply(matrix, size, zoom);
}

bool TransformList::has3DOperation() const
{
    return std::ranges::any_of(*this, [](auto& function) { return function->is3DOperation(); });
}

bool TransformList::isRepresentableIn2D() const
{
    return std::ranges::all_of(*this, [](auto& function) { return function->isRepresentableIn2D(); });
}

bool TransformList::affectedByTransformOrigin() const
{
    return std::ranges::any_of(*this, [](auto& function) { return function->isAffectedByTransformOrigin(); });
}

bool TransformList::isInvertible(const LayoutSize& size) const
{
    TransformationMatrix transform;
    apply(transform, size, ZoomFactor::none());
    return transform.isInvertible();
}

bool TransformList::containsNonInvertibleMatrix(const LayoutSize& boxSize) const
{
    return (hasTransformOfType<TransformFunctionType::Matrix>() || hasTransformOfType<TransformFunctionType::Matrix3D>()) && !isInvertible(boxSize);
}

TransformFunctionSizeDependencies TransformList::computeSizeDependencies() const
{
    TransformFunctionSizeDependencies result { };
    for (auto& function : m_value) {
        auto [isWidthDependent, isHeightDependent] = function->computeSizeDependencies();
        if (isWidthDependent)
            result.isWidthDependent = true;
        if (isHeightDependent)
            result.isHeightDependent = true;
    }
    return result;
}

// MARK: - Blending

static bool shouldFallBackToDiscreteInterpolation(const TransformList& from, const TransformList& to, const LayoutSize& boxSize)
{
    return from.containsNonInvertibleMatrix(boxSize) || to.containsNonInvertibleMatrix(boxSize);
}

auto Blending<TransformList>::canBlend(const TransformList& from, const TransformList& to, CompositeOperation compositeOperation) -> bool
{
    if (compositeOperation == CompositeOperation::Replace)
        return !shouldFallBackToDiscreteInterpolation(from, to, { });
    return true;
}


} // namespace Style
} // namespace WebCore
