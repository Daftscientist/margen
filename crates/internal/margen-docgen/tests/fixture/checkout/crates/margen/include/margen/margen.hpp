// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

class Window {
public:
    explicit Window(const WindowInit& init = {});
    Document document() const;
    template<typename F> auto batch(F&& f) const -> std::invoke_result_t<F&>
};
