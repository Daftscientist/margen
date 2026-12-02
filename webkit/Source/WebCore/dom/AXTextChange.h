// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G7 S4 (docs/cut/G7-design.md): text-change notifications as data. The editing runtime captures what
// an edit replaced (before the edit) and hands it to the AXNotificationSink together with the
// selection after the edit. The sink (axtree) turns it into the same AT notifications that
// AccessibilityReplacedText::postTextStateChangeNotification posts today.

#include <cstdint>
#include <WebCore/ContainerNode.h>
#include <WebCore/PlatformExportMacros.h>
#include <WebCore/SetSelectionOptions.h>
#include <WebCore/VisibleSelection.h>
#include <wtf/RefPtr.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

// Position of an edit boundary as an index inside a scope (moved here from accessibility/AXObjectTypes.h, unchanged).
struct VisiblePositionIndex {
    int value = -1;
    RefPtr<ContainerNode> scope;
};

struct VisiblePositionIndexRange {
    VisiblePositionIndex startIndex;
    VisiblePositionIndex endIndex;
    bool isNull() const { return startIndex.value == -1 || endIndex.value == -1; }
};

struct AXTextReplacement {
    String replacedText;           // text of the range the edit replaced; empty when nothing was replaced
    VisibleSelection selection;    // the selection after the edit; its start is the notification position
    AXTextEditType type { AXTextEditType::Unknown }; // what the edit inserted (typing, paste, insert, ...)
    // Index range of the replaced text, from AccessibilityReplacedText::replacedRange(). The editing runtime feeds it to
    // CompositeEditCommand::setRangeDeletedByUnapply (Editor.cpp, TypingCommand.cpp), so it must survive the move to data.
    VisiblePositionIndexRange replacedRange;
};

} // namespace WebCore
