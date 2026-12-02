// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G7 S5 (docs/cut/G7-design.md): the ARIA role string table, moved out of
// AccessibilityObject::ariaRoleToWebCoreRole so the page runtime, the DOM quirks and the editing
// model can map `role` attribute values without linking accessibility. The AX functions forward here.

#include <WebCore/PlatformExportMacros.h>
#include <wtf/Forward.h>
#include <wtf/Function.h>
#include <wtf/HashMap.h>
#include <wtf/HashTraits.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

enum class AccessibilityRole : uint8_t;

namespace ARIARoles {

using ReverseRoleMap = HashMap<AccessibilityRole, String, DefaultHash<int>, WTF::UnsignedWithZeroKeyHashTraits<int>>;

// The first role in the space-separated list that the table knows, else AccessibilityRole::Unknown.
WEBCORE_EXPORT AccessibilityRole ariaRoleToWebCoreRole(const String&);
// As above, skipping the roles for which skipRole returns true.
WEBCORE_EXPORT AccessibilityRole ariaRoleToWebCoreRole(const String&, NOESCAPE const Function<bool(const AccessibilityRole&)>& skipRole);
// ARIA role name for a role, keyed by std::to_underlying(role) (the computedRole table, with its synonyms).
WEBCORE_EXPORT const ReverseRoleMap& reverseRoleMap();

} // namespace ARIARoles
} // namespace WebCore
