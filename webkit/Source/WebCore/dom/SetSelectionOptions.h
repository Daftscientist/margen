// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/ScrollAlignment.h>
#include <WebCore/ScrollBehavior.h>
#include <WebCore/ScrollTypes.h>
#include <WebCore/TextGranularity.h>
#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum class CursorAlignOnScroll : bool { IfNeeded, Always };
enum class UserTriggered : bool { No, Yes };
inline constexpr auto defaultCursorAlignOnScroll = CursorAlignOnScroll::IfNeeded;
inline constexpr auto defaultSelectionGranularity = TextGranularity::CharacterGranularity;

enum class SetSelectionOption : uint32_t {
    FireSelectEvent = 1 << 0,
    CloseTyping = 1 << 1,
    ClearTypingStyle = 1 << 2,
    SpellCorrectionTriggered = 1 << 3,
    DoNotSetFocus = 1 << 4,
    DictationTriggered = 1 << 5,
    IsUserTriggered = 1 << 6,
    RevealSelection = 1 << 7,
    RevealSelectionUpToMainFrame = 1 << 8,
    SmoothScroll = 1 << 9,
    DelegateMainFrameScroll = 1 << 10,
    RevealSelectionBounds = 1 << 11,
    ForceCenterScroll = 1 << 12,
    ForBindings = 1 << 13,
    DoNotNotifyEditorClients = 1 << 14,
    MaintainLiveRange = 1 << 15,
    OnlyAllowForwardScrolling = 1 << 16
};

constexpr OptionSet<SetSelectionOption> defaultSetSelectionOptions(UserTriggered userTriggered = UserTriggered::No)
{
    OptionSet<SetSelectionOption> options { SetSelectionOption::CloseTyping, SetSelectionOption::ClearTypingStyle };
    if (userTriggered == UserTriggered::Yes)
        options.add({ SetSelectionOption::RevealSelection, SetSelectionOption::FireSelectEvent, SetSelectionOption::IsUserTriggered });
    return options;
}

enum class RevealSelectionAfterUpdate : bool { NotForced, Forced };

enum class RevealExtentOption : bool { RevealExtent, DoNotRevealExtent };

struct RevealSelectionOptions {
    SelectionRevealMode selectionRevealMode { SelectionRevealMode::Reveal };
    ScrollAlignment scrollAlignment { ScrollAlignment::alignCenterIfNeeded };
    RevealExtentOption revealExtentOption { RevealExtentOption::DoNotRevealExtent };
    ScrollBehavior scrollBehavior { ScrollBehavior::Instant };
    OnlyAllowForwardScrolling onlyAllowForwardScrolling { OnlyAllowForwardScrolling::No };
};

} // namespace WebCore
