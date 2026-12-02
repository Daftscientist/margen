// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "RenderStageServices.h"
#include "LayoutAttachment.h"
#include "RenderCompositingClient.h"
#include "RenderControlMetrics.h"
#include "RenderInvalidationClient.h"
#include "RenderLayoutClient.h"
#include "RenderPaintClient.h"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <wtf/NeverDestroyed.h>

namespace WebCore {
using DocumentRegistry = std::unordered_map<const Document*, WeakPtr<RenderStageServices>>;
using RendererRegistry = std::unordered_map<const RenderObject*, WeakPtr<RenderStageServices>>;
static DocumentRegistry& documents() { static NeverDestroyed<DocumentRegistry> map; return map; }
static RendererRegistry& renderers() { static NeverDestroyed<RendererRegistry> map; return map; }
static auto& installers() { static NeverDestroyed<std::vector<IntegratedRenderStageInstaller>> list; return list.get(); }

struct IntegratedTree {
    Ref<RenderStageServices> services;
    size_t rendererCount { 0 };
};
static auto& integratedTrees() { static NeverDestroyed<std::unordered_map<const Document*, IntegratedTree>> map; return map.get(); }
static auto& integratedBindings() { static NeverDestroyed<std::unordered_map<const RenderObject*, const Document*>> map; return map.get(); }

void attachIntegratedRenderStageServices(Document& document, RenderObject& renderer)
{
    if (installers().empty()) return; // A native caller explicitly supplies a bare context.
    auto found = integratedTrees().find(&document);
    if (found == integratedTrees().end() && !renderStageServices(document)) {
        auto services = createIntegratedRenderStageServices(document);
        documents().emplace(&document, services.get());
        found = integratedTrees().emplace(&document, IntegratedTree { std::move(services) }).first;
    }
    auto* services = renderStageServices(document);
    RELEASE_ASSERT(services);
    RELEASE_ASSERT(services->attachRenderer(renderer) == RenderStageStatus::Ok);
    RELEASE_ASSERT(integratedBindings().emplace(&renderer, &document).second);
    if (found != integratedTrees().end()) ++found->second.rendererCount;
}
void detachIntegratedRenderStageServices(RenderObject& renderer)
{
    auto binding = integratedBindings().find(&renderer);
    if (binding == integratedBindings().end()) return;
    auto* document = binding->second;
    integratedBindings().erase(binding);
    // Keep the context alive across callbacks and registry removal.
    RefPtr services = renderStageServices(renderer);
    if (services) services->detachRenderer(renderer);
    auto tree = integratedTrees().find(document);
    if (tree == integratedTrees().end()) return; // Explicit scope owns this tree.
    RELEASE_ASSERT(tree->second.rendererCount);
    if (--tree->second.rendererCount) return;
    Ref context = tree->second.services.copyRef();
    documents().erase(document); // No lookup can expose a shutting-down tree.
    integratedTrees().erase(tree);
    context->shutdown();
}

class RenderStageServices::State {
public:
    bool active { true };
    bool executing { false };
    bool sealed { false };
    RefPtr<RenderLayoutClient> layout;
    RefPtr<RenderPaintClient> paint;
    RefPtr<RenderCompositingClient> compositing;
    RefPtr<RenderInvalidationClient> invalidation;
    RefPtr<RenderControlMetrics> metrics;
    std::unordered_map<const void*, RefPtr<RenderStageClient>> families;
    std::unordered_set<RenderObject*> renderers;
    std::unordered_map<const RenderObject*, RefPtr<LayoutAttachment>> attachments;
};
RenderStageServices::RenderStageServices() : m_state(std::make_unique<State>()) { }
Ref<RenderStageServices> RenderStageServices::create() { return adoptRef(*new RenderStageServices); }
RenderStageServices::~RenderStageServices() { shutdown(); }

#define INSTALL(Name, field, Type) \
RenderStageStatus RenderStageServices::install##Name(Ref<Type>&& client) \
{ \
    if (!isActive()) return RenderStageStatus::Detached; \
    if (m_state->sealed || m_state->field) return RenderStageStatus::Busy; \
    m_state->field = std::move(client); \
    return RenderStageStatus::Ok; \
}
INSTALL(Layout, layout, RenderLayoutClient)
INSTALL(Paint, paint, RenderPaintClient)
INSTALL(Compositing, compositing, RenderCompositingClient)
INSTALL(Invalidation, invalidation, RenderInvalidationClient)
INSTALL(ControlMetrics, metrics, RenderControlMetrics)
#undef INSTALL
RenderLayoutClient* RenderStageServices::layout() const { return m_state->layout.get(); }
RenderPaintClient* RenderStageServices::paint() const { return m_state->paint.get(); }
RenderCompositingClient* RenderStageServices::compositing() const { return m_state->compositing.get(); }
RenderInvalidationClient* RenderStageServices::invalidation() const { return m_state->invalidation.get(); }
RenderControlMetrics* RenderStageServices::controlMetrics() const { return m_state->metrics.get(); }
bool RenderStageServices::isActive() const { return m_state->active; }
bool RenderStageServices::isExecuting() const { return m_state->executing; }
RenderStageStatus RenderStageServices::require(RenderStageKind kind) const
{
    if (!isActive()) return RenderStageStatus::Detached;
    switch (kind) {
    case RenderStageKind::Layout: return layout() ? RenderStageStatus::Ok : RenderStageStatus::MissingLayout;
    case RenderStageKind::Paint: return paint() ? RenderStageStatus::Ok : RenderStageStatus::MissingPaint;
    case RenderStageKind::Compositing: return compositing() ? RenderStageStatus::Ok : RenderStageStatus::MissingCompositing;
    case RenderStageKind::Invalidation: return invalidation() ? RenderStageStatus::Ok : RenderStageStatus::MissingInvalidation;
    case RenderStageKind::ControlMetrics: return controlMetrics() ? RenderStageStatus::Ok : RenderStageStatus::MissingControlMetrics;
    }
    RELEASE_ASSERT_NOT_REACHED();
}
RenderStageStatus RenderStageServices::installFamilyImpl(const void* key, Ref<RenderStageClient>&& client)
{
    if (!isActive()) return RenderStageStatus::Detached;
    if (m_state->sealed || m_state->families.contains(key)) return RenderStageStatus::Busy;
    m_state->families.emplace(key, std::move(client));
    return RenderStageStatus::Ok;
}
RenderStageClient* RenderStageServices::familyImpl(const void* key) const
{
    if (!isActive()) return nullptr;
    auto found = m_state->families.find(key);
    return found == m_state->families.end() ? nullptr : found->second.get();
}
RenderStageStatus RenderStageServices::beginExecution(RenderStageKind kind)
{
    auto status = require(kind);
    if (status != RenderStageStatus::Ok) return status;
    if (m_state->executing) return RenderStageStatus::Busy;
    m_state->sealed = true;
    m_state->executing = true;
    return RenderStageStatus::Ok;
}
void RenderStageServices::endExecution() { RELEASE_ASSERT(m_state->executing); m_state->executing = false; }
RenderStageStatus RenderStageServices::attachRenderer(RenderObject& renderer)
{
    if (!isActive()) return RenderStageStatus::Detached;
    if (renderers().contains(&renderer)) return RenderStageStatus::Busy;
    m_state->sealed = true;
    m_state->renderers.insert(&renderer);
    renderers().emplace(&renderer, *this);
    return RenderStageStatus::Ok;
}
RenderStageStatus RenderStageServices::attachLayout(RenderObject& renderer, Ref<LayoutAttachment>&& attachment)
{
    if (!isActive()) return RenderStageStatus::Detached;
    if (!m_state->renderers.contains(&renderer)) return RenderStageStatus::InvalidArgument;
    if (m_state->executing || m_state->attachments.contains(&renderer)) return RenderStageStatus::Busy;
    m_state->attachments.emplace(&renderer, std::move(attachment));
    return RenderStageStatus::Ok;
}
LayoutAttachment* RenderStageServices::layoutAttachment(const RenderObject& renderer) const
{
    auto found = m_state->attachments.find(&renderer);
    return found == m_state->attachments.end() ? nullptr : found->second.get();
}
void RenderStageServices::detachLayout(RenderObject& renderer)
{
    RELEASE_ASSERT(!m_state->executing);
    auto found = m_state->attachments.find(&renderer);
    if (found == m_state->attachments.end()) return;
    auto attachment = std::move(found->second);
    m_state->attachments.erase(found);
    attachment->willDetach(renderer);
}
void RenderStageServices::detachRenderer(RenderObject& renderer)
{
    RELEASE_ASSERT(!m_state->executing);
    if (!m_state->renderers.erase(&renderer)) return;
    renderers().erase(&renderer); // Invalidate lookup before calling upper code.
    if (invalidation()) invalidation()->willDetachRenderer(renderer);
    if (compositing()) compositing()->willDetachRenderer(renderer);
    if (paint()) paint()->willDetachRenderer(renderer);
    if (layout()) layout()->willDetachRenderer(renderer);
    detachLayout(renderer);
}
void RenderStageServices::shutdown()
{
    RELEASE_ASSERT(!m_state->executing);
    if (!isActive()) return;
    m_state->active = false;
    for (auto it = documents().begin(); it != documents().end();) {
        if (it->second.get() == this) it = documents().erase(it); else ++it;
    }
    while (!m_state->renderers.empty()) detachRenderer(**m_state->renderers.begin());
    m_state->families.clear();
    m_state->invalidation = nullptr;
    m_state->compositing = nullptr;
    m_state->paint = nullptr;
    m_state->layout = nullptr;
    m_state->metrics = nullptr;
}
RenderStageServices* renderStageServices(const Document& document)
{
    auto found = documents().find(&document);
    return found == documents().end() || !found->second || !found->second->isActive() ? nullptr : found->second.get();
}
RenderStageServices* renderStageServices(const RenderObject& renderer)
{
    auto found = renderers().find(&renderer);
    return found == renderers().end() || !found->second || !found->second->isActive() ? nullptr : found->second.get();
}
RenderTreeStageScope::RenderTreeStageScope(Document& document, Ref<RenderStageServices>&& services)
    : m_document(&document), m_services(std::move(services))
{
    RELEASE_ASSERT(m_services->isActive());
    RELEASE_ASSERT(!renderStageServices(document));
    documents().emplace(&document, m_services.get());
}
RenderTreeStageScope::~RenderTreeStageScope()
{
    auto found = documents().find(m_document);
    if (found != documents().end() && found->second.get() == m_services.ptr()) documents().erase(found);
    m_services->shutdown();
}
RenderStageRendererBinding::RenderStageRendererBinding(RenderStageServices& services, RenderObject& renderer)
    : m_services(services), m_renderer(&renderer)
{ RELEASE_ASSERT(services.attachRenderer(renderer) == RenderStageStatus::Ok); }
RenderStageRendererBinding::~RenderStageRendererBinding()
{ if (m_services) m_services->detachRenderer(*m_renderer); }
RenderStageExecutionScope::RenderStageExecutionScope(RenderStageServices& services, RenderStageKind kind)
    : m_services(services), m_status(services.beginExecution(kind)) { }
RenderStageExecutionScope::~RenderStageExecutionScope()
{ if (m_status == RenderStageStatus::Ok) m_services->endExecution(); }
void registerIntegratedRenderStageInstaller(IntegratedRenderStageInstaller installer)
{
    RELEASE_ASSERT(installer);
    RELEASE_ASSERT(std::find(installers().begin(), installers().end(), installer) == installers().end());
    installers().push_back(installer);
}
Ref<RenderStageServices> createIntegratedRenderStageServices(Document& document)
{
    auto services = RenderStageServices::create();
    for (auto installer : installers()) installer(services, document);
    return services;
}
} // namespace WebCore
