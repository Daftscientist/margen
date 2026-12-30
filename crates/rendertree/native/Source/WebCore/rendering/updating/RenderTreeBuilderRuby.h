/*
 * Copyright (C) 2017 Apple Inc. All rights reserved.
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

#pragma once

#include "RenderTreeBuilder.h"
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class RenderElement;
class RenderInline;
class RenderObject;
class RenderTreeBuilder;

class RenderTreeBuilder::Ruby {
    WTF_MAKE_TZONE_ALLOCATED(Ruby);
public:
    Ruby(RenderTreeBuilder&);

    // Whether the box arranges its children as ruby bases and annotations. The display type alone does not say so: a form
    // control, an <svg> or a <fieldset> with "display: ruby" keeps a box of its own type, and lays out its children itself.
    static bool isContainer(const RenderElement&);

    CheckedRef<RenderElement> findOrCreateParentForStyleBasedRubyChild(RenderElement& parent, const RenderObject& child, RenderObject*& beforeChild);
    void attachForStyleBasedRuby(RenderElement& parent, RenderPtr<RenderObject> child, RenderObject* beforeChild);

    // An anonymous base belongs to the ruby text after it, also when it is empty.
    static bool isBaseOfRubyText(const RenderObject&);
    // Gives the ruby box that the renderer is in the anonymous bases that a new tree would have.
    void normalizeBasesAround(RenderObject&);

private:
    RenderObject* splitBefore(RenderInline& box, RenderObject& beforeChild, Style::Display);
    RenderObject* splitAnonymousRuby(RenderInline&, RenderObject& beforeChild);
    void joinAnonymousRubiesAround(RenderObject&);

    RenderTreeBuilder& m_builder;
};

Style::ComputedStyle createAnonymousStyleForRuby(const Style::ComputedStyle& parentStyle, Style::Display);

}

