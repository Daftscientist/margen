// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "DocumentExtension.h"
#include "RenderPtr.h"
#include "StageOwnedPtr.h"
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
// The render state of a document: its render tree, and what the code that keeps the tree up to date remembers between updates.
class RenderDocumentExtension final : public DocumentExtension {
    WTF_MAKE_TZONE_ALLOCATED(RenderDocumentExtension);
public:
    explicit RenderDocumentExtension(Document&);
    ~RenderDocumentExtension() override;
    bool hasRenderView() const final { return !!renderView; }
    static RenderDocumentExtension& ensure(Document&);

    // Style composition fills in the update driver of every document that gets render state. Without it (a host that builds and
    // changes the tree itself) pendingRenderTreeUpdate and driver stay null.
    using Initializer = void (*)(RenderDocumentExtension&, Document&);
    static void setInitializer(Initializer);

    std::unique_ptr<ViewTransitionParams> inboundViewTransitionParams;
    RenderPtr<RenderView> renderView;
    StageOwnedPtr<Style::Update> pendingRenderTreeUpdate;
    StageOwnedPtr<RenderDocumentUpdateDriver> driver;
};
}
