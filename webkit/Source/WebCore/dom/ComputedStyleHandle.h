// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <utility>

namespace WebCore {

namespace Style {
class ComputedStyle;
}

// G3 D5: move-only owner of a Style::ComputedStyle, which is incomplete in dom. The destructor hands the
// style back to the style layer (DOMStyleLayer::destroyComputedStyle), so dom never instantiates its
// destructor. ElementRareData::m_computedStyle and Document's cached styles use it (N1, D1).
class ComputedStyleHandle {
public:
    ComputedStyleHandle() = default;
    explicit ComputedStyleHandle(Style::ComputedStyle* style)
        : m_style(style)
    {
    }
    ComputedStyleHandle(ComputedStyleHandle&& other)
        : m_style(std::exchange(other.m_style, nullptr))
    {
    }
    ComputedStyleHandle& operator=(ComputedStyleHandle&& other)
    {
        if (this != &other)
            reset(std::exchange(other.m_style, nullptr));
        return *this;
    }
    ComputedStyleHandle(const ComputedStyleHandle&) = delete;
    ComputedStyleHandle& operator=(const ComputedStyleHandle&) = delete;

    ~ComputedStyleHandle()
    {
        if (m_style)
            destroy(m_style);
    }

    const Style::ComputedStyle* get() const { return m_style; }
    Style::ComputedStyle* get() { return m_style; }
    explicit operator bool() const { return m_style; }

    Style::ComputedStyle* release() { return std::exchange(m_style, nullptr); }
    void reset(Style::ComputedStyle* style = nullptr)
    {
        if (auto* old = std::exchange(m_style, style))
            destroy(old);
    }

private:
    static void destroy(Style::ComputedStyle*);

    Style::ComputedStyle* m_style { nullptr };
};

} // namespace WebCore
