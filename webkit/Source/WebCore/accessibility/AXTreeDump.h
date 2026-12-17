// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// A plain-text dump of an accessibility tree, the format tests compare against (margen_drive's accessibilityTree and
// the axtree crate's dump). Moved out of Source/Margen/Engine.cpp so the format is defined once, by accessibility.

#include <WebCore/PlatformExportMacros.h>
#include <wtf/Forward.h>

namespace WebCore {

class AXCoreObject;

// One line per object, starting at root and following unignored children depth-first. Each line is indented two
// spaces per level and holds the role name (roleToString) and, when one is non-empty, the first of title, string
// value and description in double quotes. Every line, the last included, ends with '\n'.
WEBCORE_EXPORT String accessibilityTreeDump(AXCoreObject& root);

} // namespace WebCore
