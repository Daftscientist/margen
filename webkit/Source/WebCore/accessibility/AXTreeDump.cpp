// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AXTreeDump.h"

#include "AXCoreObject.h"
#include "AXUtilities.h"
#include <wtf/text/StringBuilder.h>

namespace WebCore {

static void appendObject(AXCoreObject& object, int depth, StringBuilder& out)
{
    for (int i = 0; i < depth; ++i)
        out.append("  "_s);
    out.append(roleToString(object.role()));
    String name = object.title();
    if (name.isEmpty())
        name = object.stringValue();
    if (name.isEmpty())
        name = object.description();
    if (!name.isEmpty())
        out.append(" \""_s, name, '"');
    out.append('\n');
    for (auto& child : object.unignoredChildren())
        appendObject(child.get(), depth + 1, out);
}

String accessibilityTreeDump(AXCoreObject& root)
{
    StringBuilder out;
    appendObject(root, 0, out);
    return out.toString();
}

} // namespace WebCore
