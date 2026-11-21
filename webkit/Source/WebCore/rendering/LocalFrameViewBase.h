// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/FrameView.h>
namespace WebCore {
class LocalFrameViewBase : public FrameView {
public:
    ~LocalFrameViewBase() override;
protected:
    LocalFrameViewBase() = default;
};
}
