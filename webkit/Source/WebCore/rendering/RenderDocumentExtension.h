// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "DocumentExtension.h"
#include "RenderPtr.h"
#include <memory>
#include <wtf/RefPtr.h>
#include <wtf/TZoneMalloc.h>
namespace WebCore {
class Document;
class ContentVisibilityDocumentState;
class ViewTransition;
struct ViewTransitionParams;
class RenderView;
class RenderDocumentUpdateDriver;
namespace Style { class Update; }
class RenderDocumentExtension final : public DocumentExtension {
    WTF_MAKE_TZONE_ALLOCATED(RenderDocumentExtension);
public:
    explicit RenderDocumentExtension(Document&);
    ~RenderDocumentExtension() override;
    bool hasRenderView() const final { return !!renderView; }
    static RenderDocumentExtension& ensure(Document&);
    std::unique_ptr<ContentVisibilityDocumentState> contentVisibilityDocumentState;
    RefPtr<ViewTransition> activeViewTransition;
    std::unique_ptr<ViewTransitionParams> inboundViewTransitionParams;
    RenderPtr<RenderView> renderView;
    std::unique_ptr<Style::Update> pendingRenderTreeUpdate;
    std::unique_ptr<RenderDocumentUpdateDriver> driver;
};
void registerDocumentUpdateDriver();
}
