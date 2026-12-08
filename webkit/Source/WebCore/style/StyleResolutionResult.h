// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 S11: lower, render-free result of a style resolution pass. Field types and
// defaults are copied exactly from Style::ElementUpdate/TextUpdate in StyleUpdate.h;
// P11 makes those names aliases of these records. Traversal roots, rebuild roots
// and renderer application are compose (stylecompose) state, never recorded here.

#include <WebCore/StyleChange.h>
#include "StyleRenderInputs.h"
#include <limits>
#include <memory>
#include <wtf/CheckedPtr.h>
#include <wtf/FastMalloc.h>
#include <wtf/OptionSet.h>
#include <wtf/Ref.h>
#include <wtf/RefPtr.h>
#include <wtf/Vector.h>

namespace WebCore {
class Element;
class SVGElement;
class Text;
namespace Style {
namespace ResolutionRecords {

struct ElementUpdate {
    std::unique_ptr<ComputedStyle> style;
    OptionSet<Change> changes { };
    bool recompositeLayer { false };
    bool mayNeedRebuildRoot { false };
};

struct TextUpdate {
    unsigned offset { 0 };
    unsigned length { std::numeric_limits<unsigned>::max() };
    std::optional<std::unique_ptr<ComputedStyle>> inheritedDisplayContentsStyle;
};

// Results retain targets and their application-time parents until application or
// destruction, even after unlinking. A null parent means no parent was supplied;
// a retained parent records resolution-time ancestry, not current DOM ancestry.
// The target is the real element or pseudo element being updated. Pseudo identity
// resolution happens before creating this owning record.
// Update::addElement(Element&, Element* parent, ElementUpdate&&) as a record.
struct ElementUpdateRecord {
    Ref<WebCore::Element> element;
    RefPtr<WebCore::Element> parent;
    ElementUpdate update;
};

// Update::addText(Text&, Element* parent, TextUpdate&&) as a record.
struct TextUpdateRecord {
    Ref<WebCore::Text> text;
    RefPtr<WebCore::Element> parent;
    TextUpdate update;
};

} // namespace ResolutionRecords

// Read access to the element styles that a resolution pass has produced but not yet applied. Query evaluation
// that needs a container's style (style() container queries) reads it here: the container's renderer still
// holds the previous pass's style. The compose pipeline's pending update record implements it; a renderer-free
// caller passes none (P11; the old code held the compose-side Update directly).
class StylePendingElementStyles : public CanMakeCheckedPtr<StylePendingElementStyles, WTF::DefaultedOperatorEqual::No, WTF::CheckedPtrDeleteCheckException::Yes> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(StylePendingElementStyles);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(StylePendingElementStyles);
public:
    virtual ~StylePendingElementStyles() = default;
    virtual const ComputedStyle* pendingElementStyle(const WebCore::Element&) const = 0;
};

// Root/document-level outcome. initialContainingBlockUpdate is exactly
// Update::addInitialContainingBlockUpdate's payload; applying it (including RenderView
// column progression) is a compose action.
struct StyleRootStyleChanges {
    std::unique_ptr<ComputedStyle> initialContainingBlockUpdate;
};

struct StyleResolutionResult {
    Vector<ResolutionRecords::ElementUpdateRecord> elements;
    Vector<ResolutionRecords::TextUpdateRecord> texts;
    Vector<Ref<WebCore::SVGElement>> svgRendererUpdates; // Update::addSVGRendererUpdate
    StyleRootStyleChanges root;
};

} // namespace Style
} // namespace WebCore
