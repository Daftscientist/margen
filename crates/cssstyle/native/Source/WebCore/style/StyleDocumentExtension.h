// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "DocumentExtension.h"
#include "StyleDocumentScope.h"
#include "FontSelector.h"
#include "ComputedStyleHandle.h"
#include <memory>
#include <wtf/TZoneMalloc.h>
#include <wtf/UniqueRef.h>

namespace WebCore {
class ConstantPropertyMap;
class MediaQueryMatcher;
class StyleDocumentExtension final : public DocumentExtension {
    WTF_MAKE_TZONE_ALLOCATED(StyleDocumentExtension);
public:
    explicit StyleDocumentExtension(Document&);
    ~StyleDocumentExtension() override;
    static StyleDocumentExtension& ensure(Document&);
    // Heap-allocated, as Document's m_styleScope was: Style::Scope is a CanMakeCheckedPtr class, whose deletion must go through its
    // class operator delete (WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR). A by-value member trips the CheckedPtr deletion assertion of
    // assertion-enabled builds (check-phase1 D8/D9) when the document is destroyed.
    UniqueRef<Style::DocumentScope> scope;
    RefPtr<MediaQueryMatcher> mediaQueryMatcher;
    RefPtr<FontSelector> fontSelector;
    std::unique_ptr<ConstantPropertyMap> constantPropertyMap;
    ComputedStyleHandle initialContainingBlockStyle;
    mutable ComputedStyleHandle cachedInitialStyle;
};
}
