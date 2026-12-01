/*
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2014 Google Inc. All rights reserved.
 * Copyright (C) 2012 Nokia Corporation and/or its subsidiary(-ies)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
*/

#include "config.h"
#include "HitTestResult.h"
#include "Element.h"
#include "FrameDestructionObserverInlines.h"
#include "FrameTree.h"
#include "LocalFrame.h"
#include "NodeDocument.h"

namespace WebCore {

LocalFrame* HitTestResult::innerNodeFrame() const
{
    if (m_innerNonSharedNode)
        return m_innerNonSharedNode->document().frame();
    if (m_innerNode)
        return m_innerNode->document().frame();
    return 0;
}

LocalFrame* HitTestResult::frame() const
{
    if (m_innerNonSharedNode)
        return m_innerNonSharedNode->document().frame();

    return nullptr;
}

RefPtr<Frame> HitTestResult::targetFrame() const
{
    if (!m_innerURLElement)
        return nullptr;

    RefPtr frame = m_innerURLElement->document().frame();
    if (!frame)
        return nullptr;

    return frame->tree().findBySpecifiedName(protect(m_innerURLElement)->target(), *frame);
}

} // namespace WebCore
