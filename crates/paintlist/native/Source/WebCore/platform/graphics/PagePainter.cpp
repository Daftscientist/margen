// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "PagePainter.h"

#include "DisplayListRecorderImpl.h"
#include <wtf/Assertions.h>

namespace WebCore {

// Read and written on the engine thread only, like the paint backend registry.
static PagePainter* s_pagePainter;

void installPagePainter(PagePainter& painter)
{
    RELEASE_ASSERT_WITH_MESSAGE(!s_pagePainter || s_pagePainter == &painter, "a page painter is already installed");
    s_pagePainter = &painter;
}

bool hasPagePainter()
{
    return s_pagePainter;
}

Expected<PageRecording, PageRecordingError> recordPage(EventTarget& target)
{
    if (!s_pagePainter)
        return makeUnexpected(PageRecordingError::NoPagePainter);
    auto size = s_pagePainter->pictureSize(target);
    if (!size)
        return makeUnexpected(PageRecordingError::NotPaintable);
    // The recorder's initial clip is the picture: nothing outside it is part of the list's surface.
    DisplayList::RecorderImpl recorder(*size);
    s_pagePainter->paint(target, recorder);
    return PageRecording { recorder.takeDisplayList(), *size };
}

} // namespace WebCore
