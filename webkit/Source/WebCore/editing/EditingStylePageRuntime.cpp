// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// EditingStyle and StyleChange members that read the frame's selection and editor. The class is an
// editing model (dom/editing/EditingStyle.h); only these bodies are page-layer behaviour.

// The bodies below were moved from editing/EditingStyle.cpp; its copyright notice and license follow.
/*
 * Copyright (C) 2007-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2010, 2011 Google Inc. All rights reserved.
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
#include "EditingStyle.h"

#include "Document.h"
#include "Editor.h"
#include "FrameDestructionObserverInlines.h"
#include "FrameSelection.h"
#include "LocalFrameInlines.h"
#include "MutableStyleProperties.h"
#include "NodeDocument.h"
#include "Position.h"

namespace WebCore {

void EditingStyle::mergeTypingStyle(Document& document)
{
    RefPtr<EditingStyle> typingStyle = document.frame()->selection().typingStyle();
    if (!typingStyle || typingStyle == this)
        return;

    mergeStyle(protect(typingStyle->style()).get(), CSSPropertyOverrideMode::OverrideValues);
}

static std::optional<bool> shouldStyleWithCSSForStyleChange(EditingStyle* style, const Position& position)
{
    RefPtr document = position.deprecatedNode() ? &position.deprecatedNode()->document() : nullptr;
    if (!style || style->isEmpty() || !document || !document->frame())
        return std::nullopt;
    return document->editor().shouldStyleWithCSS();
}

StyleChange::StyleChange(EditingStyle* style, const Position& position)
    : StyleChange(style, position, shouldStyleWithCSSForStyleChange(style, position))
{
}

} // namespace WebCore
