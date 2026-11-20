/*
 * Copyright (C) 2007-2025 Apple Inc. All rights reserved.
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

#include "ActiveDOMObject.h"
#include "CSSFontFace.h"
#include "CSSPropertyNames.h"
#include <wtf/UniqueRef.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

template<typename> class ExceptionOr;

class FontFace final : public RefCounted<FontFace>, public ActiveDOMObject, public CSSFontFaceClient {
public:
    struct Descriptors {
        String style;
        String weight;
        String width;
        String unicodeRange;
        String featureSettings;
        String display;
        String ascentOverride;
        String descentOverride;
        String lineGapOverride;
        String sizeAdjust;
    };
    
    // The source is a CSS src descriptor value (the ArrayBuffer sources and the loaded promise went with JS).
    static Ref<FontFace> create(ScriptExecutionContext&, const AtomString& family, const String& source, const Descriptors&);
    static Ref<FontFace> create(ScriptExecutionContext*, CSSFontFace&);
    virtual ~FontFace();

    // ContextDestructionObserver.
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    USING_CAN_MAKE_WEAKPTR(CSSFontFaceClient);

    ExceptionOr<void> setFamily(ScriptExecutionContext&, const AtomString&);
    ExceptionOr<void> setStyle(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setWeight(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setWidth(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setUnicodeRange(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setFeatureSettings(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setDisplay(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setAscentOverride(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setDescentOverride(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setLineGapOverride(ScriptExecutionContext&, const String&);
    ExceptionOr<void> setSizeAdjust(ScriptExecutionContext&, const String&);

    AtomString family() const;
    String style() const;
    String weight() const;
    String width() const;
    String unicodeRange() const;
    String featureSettings() const;
    String display() const;
    String ascentOverride() const;
    String descentOverride() const;
    String lineGapOverride() const;
    String sizeAdjust() const;

    enum class LoadStatus { Unloaded, Loading, Loaded, Error };
    LoadStatus NODELETE status() const;

    void load();

    void adopt(CSSFontFace&);

    CSSFontFace& backing() { return m_backing; }

    void fontStateChanged(CSSFontFace&, CSSFontFace::Status oldState, CSSFontFace::Status newState) final;

private:
    explicit FontFace(CSSFontSelector&);
    explicit FontFace(ScriptExecutionContext*, CSSFontFace&);

    void setErrorState();

    Ref<CSSFontFace> m_backing;
};

}
