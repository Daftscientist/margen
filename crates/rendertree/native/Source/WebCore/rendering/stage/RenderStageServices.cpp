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
#include <array>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <utility>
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
    // Without installers a renderer is bound only to the context its document was given (RenderTreeStageScope), if any.
    if (installers().empty() && !renderStageServices(document)) return;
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
    std::array<bool, 5> used { };
    // Set when detachService really detached a client: its typed families were
    // already notified for every live renderer, so detachRenderer must not repeat it.
    std::array<bool, 5> serviceDetached { };
    RefPtr<RenderLayoutClient> layout;
    RefPtr<RenderPaintClient> paint;
    RefPtr<RenderCompositingClient> compositing;
    RefPtr<RenderInvalidationClient> invalidation;
    RefPtr<RenderControlMetrics> metrics;
    std::unordered_map<const void*, Ref<RenderStageFamilySlot>> families;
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
    if (m_state->executing || m_state->used[static_cast<size_t>(RenderStageKind::Name)] || m_state->field) return RenderStageStatus::Busy; \
    m_state->field = std::move(client); \
    return RenderStageStatus::Ok; \
}
INSTALL(Layout, layout, RenderLayoutClient)
INSTALL(Paint, paint, RenderPaintClient)
INSTALL(Compositing, compositing, RenderCompositingClient)
INSTALL(Invalidation, invalidation, RenderInvalidationClient)
INSTALL(ControlMetrics, metrics, RenderControlMetrics)
#undef INSTALL

#define CLIENT(Name, field, Type, method) \
Type* RenderStageServices::method() const \
{ \
    if (!isActive()) return nullptr; \
    if (m_state->field) m_state->used[static_cast<size_t>(RenderStageKind::Name)] = true; \
    return m_state->field.get(); \
}
CLIENT(Layout, layout, RenderLayoutClient, layout)
CLIENT(Paint, paint, RenderPaintClient, paint)
CLIENT(Compositing, compositing, RenderCompositingClient, compositing)
CLIENT(Invalidation, invalidation, RenderInvalidationClient, invalidation)
CLIENT(ControlMetrics, metrics, RenderControlMetrics, controlMetrics)
#undef CLIENT
bool RenderStageServices::isActive() const { return m_state->active; }
bool RenderStageServices::isExecuting() const { return m_state->executing; }
RenderStageStatus RenderStageServices::require(RenderStageKind kind) const
{
    if (!isActive()) return RenderStageStatus::Detached;
    switch (kind) {
    case RenderStageKind::Layout: return m_state->layout ? RenderStageStatus::Ok : RenderStageStatus::MissingLayout;
    case RenderStageKind::Paint: return m_state->paint ? RenderStageStatus::Ok : RenderStageStatus::MissingPaint;
    case RenderStageKind::Compositing: return m_state->compositing ? RenderStageStatus::Ok : RenderStageStatus::MissingCompositing;
    case RenderStageKind::Invalidation: return m_state->invalidation ? RenderStageStatus::Ok : RenderStageStatus::MissingInvalidation;
    case RenderStageKind::ControlMetrics: return m_state->metrics ? RenderStageStatus::Ok : RenderStageStatus::MissingControlMetrics;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

bool RenderStageServices::wasDetached(RenderStageKind kind) const { return m_state->serviceDetached[static_cast<size_t>(kind)]; }

Ref<RenderStageFamilySlot> RenderStageServices::familySlot(const void* key)
{
    auto found = m_state->families.find(key);
    if (found != m_state->families.end()) return found->second.copyRef();
    auto slot = adoptRef(*new RenderStageFamilySlot);
    m_state->families.emplace(key, slot.copyRef());
    return slot;
}
RenderStageStatus RenderStageServices::installFamilyImpl(const void* key, Ref<RenderStageClient>&& client, std::optional<RenderStageKind> kind, RenderStageFamilyLifecycle* lifecycle)
{
    if (!isActive()) return RenderStageStatus::Detached;
    if (m_state->executing) return RenderStageStatus::Busy;
    auto slot = familySlot(key);
    if (slot->m_client) return RenderStageStatus::Busy;
    slot->m_kind = kind;
    slot->m_lifecycle = lifecycle;
    slot->m_client = std::move(client);
    return RenderStageStatus::Ok;
}
void RenderStageServices::notifyFamilyDetach(RenderObject& renderer, std::optional<RenderStageKind> kind)
{
    // Snapshot slots: a callback can install a different family without
    // invalidating iteration, and cannot destroy another callback's client.
    std::vector<Ref<RenderStageFamilySlot>> callbacks;
    for (auto& [key, slot] : m_state->families) {
        if (slot->m_kind == kind && slot->m_lifecycle)
            callbacks.push_back(slot.copyRef());
    }
    for (auto& slot : callbacks)
        slot->m_lifecycle->willDetachRenderer(renderer);
}
// Detaching a service tells the base client and every typed family of that kind
// about each live renderer (live renderers are not marked for layout or repaint;
// the service itself is gone). A later detachRenderer does not repeat the family
// callbacks of a detached kind. The typed-family hook (RenderStageFamilyLifecycle)
// is otherwise delivered once per renderer, at detachRenderer.
RenderStageStatus RenderStageServices::detachService(RenderStageKind kind)
{
    if (!isActive()) return RenderStageStatus::Detached;
    if (m_state->executing) return RenderStageStatus::Busy;
    // Clear the capability first, so callbacks cannot use stale family handles.
    switch (kind) {
#define DETACH(Name, field) \
    case RenderStageKind::Name: { \
        auto client = std::exchange(m_state->field, nullptr); \
        if (client) { \
            m_state->serviceDetached[static_cast<size_t>(RenderStageKind::Name)] = true; \
            for (auto* renderer : m_state->renderers) { \
                client->willDetachRenderer(*renderer); \
                notifyFamilyDetach(*renderer, kind); \
                if (kind == RenderStageKind::Layout) detachLayout(*renderer); \
            } \
        } \
        break; \
    }
    DETACH(Layout, layout)
    DETACH(Paint, paint)
    DETACH(Compositing, compositing)
    DETACH(Invalidation, invalidation)
#undef DETACH
    case RenderStageKind::ControlMetrics: {
        auto client = std::exchange(m_state->metrics, nullptr);
        if (client) {
            m_state->serviceDetached[static_cast<size_t>(RenderStageKind::ControlMetrics)] = true;
            for (auto* renderer : m_state->renderers)
                notifyFamilyDetach(*renderer, kind);
        }
        break;
    }
    }
    return RenderStageStatus::Ok;
}
RenderStageStatus RenderStageServices::use(RenderStageKind kind)
{
    auto status = require(kind);
    if (status == RenderStageStatus::Ok) m_state->used[static_cast<size_t>(kind)] = true;
    return status;
}
RenderStageStatus RenderStageServices::beginExecution(RenderStageKind kind)
{
    auto status = require(kind);
    if (status != RenderStageStatus::Ok) return status;
    if (m_state->executing) return RenderStageStatus::Busy;
    m_state->used[static_cast<size_t>(kind)] = true;
    m_state->executing = true;
    return RenderStageStatus::Ok;
}
void RenderStageServices::endExecution() { RELEASE_ASSERT(m_state->executing); m_state->executing = false; }
RenderStageStatus RenderStageServices::attachRenderer(RenderObject& renderer)
{
    if (!isActive()) return RenderStageStatus::Detached;
    if (renderers().contains(&renderer)) return RenderStageStatus::Busy;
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
    // Typed families hear about the detach whether or not the base client of
    // their kind is installed (a native context may supply the family alone).
    // Only a service that detachService already detached has told them before.
    auto deliver = [&](RenderStageKind kind, auto* client) {
        if (client)
            client->willDetachRenderer(renderer);
        if (client || !m_state->serviceDetached[static_cast<size_t>(kind)])
            notifyFamilyDetach(renderer, kind);
    };
    deliver(RenderStageKind::Invalidation, m_state->invalidation.get());
    deliver(RenderStageKind::Compositing, m_state->compositing.get());
    deliver(RenderStageKind::Paint, m_state->paint.get());
    deliver(RenderStageKind::Layout, m_state->layout.get());
    if (m_state->metrics || !m_state->serviceDetached[static_cast<size_t>(RenderStageKind::ControlMetrics)])
        notifyFamilyDetach(renderer, RenderStageKind::ControlMetrics);
    notifyFamilyDetach(renderer, std::nullopt);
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
static bool serviceNeverInstalled(const RenderObject& renderer, RenderStageKind kind, RenderStageStatus missing)
{
    auto* services = renderStageServices(renderer);
    return !services || (services->require(kind) == missing && !services->wasDetached(kind));
}
bool layoutServiceNeverInstalled(const RenderObject& renderer) { return serviceNeverInstalled(renderer, RenderStageKind::Layout, RenderStageStatus::MissingLayout); }
bool paintServiceNeverInstalled(const RenderObject& renderer) { return serviceNeverInstalled(renderer, RenderStageKind::Paint, RenderStageStatus::MissingPaint); }
Ref<RenderStageServices> createIntegratedRenderStageServices(Document& document)
{
    auto services = RenderStageServices::create();
    for (auto installer : installers()) installer(services, document);
    return services;
}
} // namespace WebCore
