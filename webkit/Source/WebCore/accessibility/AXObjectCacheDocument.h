// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// A document's accessibility cache, for accessibility code. The document keeps its cache as an AXNotificationSink
// (dom/AXNotificationSink.h), the interface the DOM and the page runtime see; only accessibility knows that the sink is
// an AXObjectCache. These replace the former Document::existingAXObjectCache()/axObjectCache() members, which were
// defined in the page runtime (page/DocumentPageRuntime.cpp), so accessibility no longer links against it for them.
//
// They are free functions with names of their own (not axObjectCache(const Document&)): accessibility objects have an
// axObjectCache() member, which would hide a free function of the same name inside their member functions.

#include <WebCore/AXObjectCache.h>
#include <WebCore/Document.h>

namespace WebCore {

// The document's cache, or null when it has none yet (or accessibility is off).
inline AXObjectCache* existingAXObjectCache(const Document& document)
{
    return static_cast<AXObjectCache*>(document.axSink());
}

// The document's cache, created if needed; null when accessibility is off or no accessibility layer is composed.
inline AXObjectCache* ensureAXObjectCache(const Document& document)
{
    return static_cast<AXObjectCache*>(document.ensureAXSink());
}

} // namespace WebCore
