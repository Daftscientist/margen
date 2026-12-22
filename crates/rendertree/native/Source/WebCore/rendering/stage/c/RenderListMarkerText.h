// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 C1. The text a list marker draws and measures, shared by its layout half (the intrinsic width) and
// its paint half (the glyphs and the disclosure triangle). Defined in RenderListMarker.cpp; they were
// file-local there and are unchanged.

#include "RenderListMarker.h"
#include "TextRun.h"

namespace WebCore {

class Document;
class FontCascade;

struct TextRunWithUnderlyingString {
    TextRun textRun;
    String underlyingString;
    operator const TextRun&() const { return textRun; }
};

FontCascade disclosureMarkerFontCascade(const Style::ComputedStyle&, Document&);
TextRunWithUnderlyingString textRunForContent(ListMarkerTextContent, const Style::ComputedStyle&);

} // namespace WebCore
