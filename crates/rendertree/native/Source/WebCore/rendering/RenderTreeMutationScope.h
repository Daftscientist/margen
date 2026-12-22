// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore {

// Alive for as long as a RenderTreeBuilder exists, that is while the render tree is being built or changed. Code that can be
// reached from inside such a change (accessibility notifications, for one) asks isActive() to know it must not resolve style
// or change the tree: style resolution that starts a second tree update trips the builder's re-entrancy check.
//
// This is a separate type so that those callers need no RenderTreeBuilder (the renderer-construction code) and so no link
// to the tree updater. Counting rather than a flag, because builders for different views can be nested.
class RenderTreeMutationScope {
public:
    RenderTreeMutationScope() { ++s_activeCount; }
    ~RenderTreeMutationScope() { --s_activeCount; }
    RenderTreeMutationScope(const RenderTreeMutationScope&) = delete;
    RenderTreeMutationScope& operator=(const RenderTreeMutationScope&) = delete;

    static bool isActive() { return s_activeCount; }

private:
    static inline unsigned s_activeCount { 0 };
};

} // namespace WebCore
