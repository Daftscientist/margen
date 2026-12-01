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
#include "CSSToLengthConversionData.h"

#include "FloatSize.h"

namespace WebCore {

CSSToLengthConversionData::CSSToLengthConversionData() = default;
CSSToLengthConversionData::CSSToLengthConversionData(const CSSToLengthConversionData&) = default;
CSSToLengthConversionData::CSSToLengthConversionData(CSSToLengthConversionData&&) = default;

CSSToLengthConversionData::CSSToLengthConversionData(const CSSResolutionContext& context, std::optional<float> zoom, CSS::RangeZoomOptions rangeZoomOption)
    : m_context(&context)
    , m_zoom(zoom)
    , m_rangeZoomOption(rangeZoomOption)
{
}

CSSToLengthConversionData::CSSToLengthConversionData(const CSSResolutionContext& context, Ref<const RefCountedCSSResolutionContext>&& owner, std::optional<float> zoom, CSS::RangeZoomOptions rangeZoomOption)
    : m_owner(WTF::move(owner))
    , m_context(&context)
    , m_zoom(zoom)
    , m_rangeZoomOption(rangeZoomOption)
{
}

CSSToLengthConversionData::~CSSToLengthConversionData() = default;

float CSSToLengthConversionData::zoom() const
{
    return m_zoom.value_or(m_context ? m_context->usedZoom() : 1.f);
}

FloatSize CSSToLengthConversionData::defaultViewportFactor() const
{
    return m_context ? m_context->viewportFactor(CSSViewportUnitKind::Default) : FloatSize { };
}

FloatSize CSSToLengthConversionData::smallViewportFactor() const
{
    return m_context ? m_context->viewportFactor(CSSViewportUnitKind::Small) : FloatSize { };
}

FloatSize CSSToLengthConversionData::largeViewportFactor() const
{
    return m_context ? m_context->viewportFactor(CSSViewportUnitKind::Large) : FloatSize { };
}

FloatSize CSSToLengthConversionData::dynamicViewportFactor() const
{
    return m_context ? m_context->viewportFactor(CSSViewportUnitKind::Dynamic) : FloatSize { };
}

void CSSToLengthConversionData::setUsesContainerUnits() const
{
    if (m_context)
        m_context->setUsesContainerUnits();
}

bool CSSToLengthConversionData::evaluationTimeZoomEnabled() const
{
    ASSERT(m_context);
    return m_context->evaluationTimeZoomEnabled();
}

} // namespace WebCore
