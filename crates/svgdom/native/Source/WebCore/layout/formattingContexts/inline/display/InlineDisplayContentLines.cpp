/*
 * Copyright (C) 2023 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

// Reading the published lines (InlineDisplay::Content). Renderers and their iterators read them; writing them, during
// line layout, is InlineDisplayContent.cpp in boxlayout.

#include "config.h"
#include "InlineDisplayContent.h"

namespace WebCore {
namespace InlineDisplay {

// Installed by the paint side (see GlyphDisplayListCacheRemoval.cpp); constant-initialized, so no global constructor.
static GlyphDisplayListCacheRemovalFunction glyphDisplayListCacheRemovalFunction { nullptr };

void setGlyphDisplayListCacheRemovalFunction(GlyphDisplayListCacheRemovalFunction function)
{
    RELEASE_ASSERT(function);
    // Exactly one glyph display-list cache exists per process; installing a different function would orphan its entries.
    RELEASE_ASSERT(!glyphDisplayListCacheRemovalFunction || glyphDisplayListCacheRemovalFunction == function);
    glyphDisplayListCacheRemovalFunction = function;
}

void notifyGlyphDisplayListCacheRemoval(const Box& box)
{
    // A box is only marked by a cache that installed its removal function first. Leaving the entry behind would let a
    // later box at the same address pick up a stale display list, so a missing function is a hard error.
    RELEASE_ASSERT_WITH_MESSAGE(glyphDisplayListCacheRemovalFunction, "A display box was marked as cached, but no glyph display-list cache removal function is installed");
    glyphDisplayListCacheRemovalFunction(box);
}

std::optional<Line::Ellipsis> Content::lineEllipsis(size_t lineIndex) const
{
    if (!lines[lineIndex].hasEllipsis())
        return { };

    if (!lineEllipses) {
        ASSERT_NOT_REACHED();
        return { };
    }
    if (lineEllipses->size() <= lineIndex) {
        ASSERT_NOT_REACHED();
        return { };
    }
    return lineEllipses->at(lineIndex);
}

} // namespace InlineDisplay
} // namespace WebCore
