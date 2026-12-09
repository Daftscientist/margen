// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "DocumentExtension.h"
#include "StyleDocumentScope.h"
#include "FontSelector.h"
#include "ComputedStyleHandle.h"
#include <memory>
#include <wtf/TZoneMalloc.h>

namespace WebCore {
class ConstantPropertyMap;
class MediaQueryMatcher;
class StyleDocumentExtension final : public DocumentExtension {
    WTF_MAKE_TZONE_ALLOCATED(StyleDocumentExtension);
public:
    explicit StyleDocumentExtension(Document&);
    ~StyleDocumentExtension() override;
    static StyleDocumentExtension& ensure(Document&);
    // Heap-allocated: Style::Scope is a CanMakeCheckedPtr, which accepts only objects freed through the checked delete (assert builds trap a member).
    std::unique_ptr<Style::DocumentScope> scope;
    RefPtr<MediaQueryMatcher> mediaQueryMatcher;
    RefPtr<FontSelector> fontSelector;
    std::unique_ptr<ConstantPropertyMap> constantPropertyMap;
    ComputedStyleHandle initialContainingBlockStyle;
    mutable ComputedStyleHandle cachedInitialStyle;
};
}
