/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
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
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

namespace WebCore {

class LegacyInlineTextBox;

// The text boxes of legacy line layout (SVG text) call this when they are destroyed or told to leave the cache; a no-op while no
// cache is installed, because then no box can be in it.
void removeBoxFromGlyphDisplayListCache(const LegacyInlineTextBox&);
using LegacyTextBoxGlyphCacheRemovalFunction = void (*)(const LegacyInlineTextBox&);
WEBCORE_EXPORT void setGlyphDisplayListCacheRemovalFunction(LegacyTextBoxGlyphCacheRemovalFunction);

// Makes both kinds of text boxes, InlineDisplay::Box and LegacyInlineTextBox, tell the glyph display list cache when they go.
// Painting calls it before anything paints; installing it again is harmless.
WEBCORE_EXPORT void installGlyphDisplayListCacheRemoval();

} // namespace WebCore
