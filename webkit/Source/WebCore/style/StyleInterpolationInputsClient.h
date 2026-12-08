// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D8/P9: an Interpolation::Client that answers from plain StyleAnimationInputs, so pure interpolation
// (arithmetic, discrete fallback, transform prefix and accumulation) runs with no renderer and no animation
// runtime. The integrated KeyframeEffect implements Client itself, reading the live box; detached callers
// (and the cssstyle contract tests) use this.

#include "StyleAnimationInputs.h"
#include "StyleInterpolationClient.h"
#include <wtf/Assertions.h>

namespace WebCore::Style::Interpolation {

// Borrows the document and the inputs for the duration of the interpolation pass.
class InputsClient final : public Client {
public:
    InputsClient(Document* document, const StyleAnimationInputs& inputs)
        : m_document(document)
        , m_inputs(inputs)
    {
    }

    Document* document() const final { return m_document; }
    const ComputedStyle& currentStyle() const final
    {
        RELEASE_ASSERT(m_inputs.currentStyle);
        return *m_inputs.currentStyle;
    }
    std::optional<unsigned> transformFunctionListPrefix() const final { return m_inputs.transformFunctionListPrefix; }
    std::optional<LayoutSize> referenceBoxSize() const final { return m_inputs.referenceBoxSize; }

private:
    Document* m_document;
    const StyleAnimationInputs& m_inputs;
};

} // namespace WebCore::Style::Interpolation
