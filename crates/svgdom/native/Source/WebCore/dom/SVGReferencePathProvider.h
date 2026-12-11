// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DocumentExtension.h>
#include <WebCore/Path.h>
#include <optional>

namespace WebCore {
class TreeScope;

// The SVG document extension's geometry contract. Kept separate from DocumentExtension.h so that
// ordinary DOM clients never acquire the geometry headers of an optional namespace.
class SVGReferencePathProvider : public SVGDocumentExtensionHooks {
public:
    // Same local-IRI/scoping and geometry rules as SVGURIReference + pathFromGraphicsElement.
    // Remote and missing targets keep their fragment/empty-path behavior; this does not fetch.
    virtual std::optional<Path> resolveReferencePath(const String&, const TreeScope&) = 0;
};
} // namespace WebCore
