// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CanMakeWeakPtr.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>
#include <wtf/WeakPtr.h>

namespace WebCore {
class Document;
class RenderObject;
class LayoutAttachment;
class RenderLayoutClient;
class RenderPaintClient;
class RenderCompositingClient;
class RenderInvalidationClient;
class RenderControlMetrics;

enum class RenderStageStatus : uint8_t {
    Ok, MissingLayout, MissingPaint, MissingCompositing, MissingInvalidation,
    MissingControlMetrics, NeedsLayout, Busy, Detached, InvalidArgument
};
enum class RenderStageKind : uint8_t { Layout, Paint, Compositing, Invalidation, ControlMetrics };

// Family interfaces derive from this and add exact, typed operations in their
// package header. RefPtr destruction must dispatch virtually into the owner.
class RenderStageClient : public AbstractRefCountedAndCanMakeWeakPtr<RenderStageClient> {
public:
    virtual ~RenderStageClient() = default;
};

// Optional typed-family teardown hook. The owning family slot retains the
// client while callbacks run; this base never owns the renderer or service.
class RenderStageFamilyLifecycle {
public:
    virtual void willDetachRenderer(RenderObject&) = 0;
protected:
    virtual ~RenderStageFamilyLifecycle() = default;
};

// Handles cache a stable typed slot, including when a family is not yet
// installed. Installing a late capability fills the slot; immutable dispatch
// tables are never replaced. Optional capability gates revoke cached handles
// on detach without a per-call family-registry lookup.
class RenderStageFamilySlot final : public RefCounted<RenderStageFamilySlot> {
public:
    RenderStageClient* client() const { return m_client.get(); }
    std::optional<RenderStageKind> kind() const { return m_kind; }
private:
    friend class RenderStageServices;
    RefPtr<RenderStageClient> m_client;
    std::optional<RenderStageKind> m_kind;
    RenderStageFamilyLifecycle* m_lifecycle { nullptr };
};

template<typename Family> inline constexpr uint8_t renderStageFamilyKey = 0;
class RenderStageServices;
template<typename Family> class RenderStageFamilyHandle {
public:
    RenderStageFamilyHandle(RenderStageServices&, Ref<RenderStageFamilySlot>&&);
    Family* get() const;
    Family* operator->() const { auto* client = get(); RELEASE_ASSERT(client); return client; }
    explicit operator bool() const { return get(); }
private:
    WeakPtr<RenderStageServices> m_services;
    Ref<RenderStageFamilySlot> m_slot;
};

class RenderStageServices final : public RefCounted<RenderStageServices>, public CanMakeWeakPtr<RenderStageServices> {
public:
    static Ref<RenderStageServices> create();
    ~RenderStageServices();
    // A renderer binding seals nothing. Each service can attach later, even
    // after other services execute. Getting a client or executing its stage
    // marks that service used; after detach, used services cannot be replaced.
    // Detach revokes capability-gated family handles and destroys attachments,
    // but leaves the tree and its renderer identities available for inspection.
    RenderStageStatus detachService(RenderStageKind);
    RenderStageStatus installLayout(Ref<RenderLayoutClient>&&);
    RenderStageStatus installPaint(Ref<RenderPaintClient>&&);
    RenderStageStatus installCompositing(Ref<RenderCompositingClient>&&);
    RenderStageStatus installInvalidation(Ref<RenderInvalidationClient>&&);
    RenderStageStatus installControlMetrics(Ref<RenderControlMetrics>&&);
    RenderLayoutClient* layout() const;
    RenderPaintClient* paint() const;
    RenderCompositingClient* compositing() const;
    RenderInvalidationClient* invalidation() const;
    RenderControlMetrics* controlMetrics() const;
    RenderStageStatus require(RenderStageKind) const;
    // True once detachService really detached an installed client of this kind. Renderers that executed
    // that service before may still hold its state (for example float lists), so a caller that needs the
    // service to maintain that state can tell "never attached" from "attached, then detached".
    bool wasDetached(RenderStageKind) const;

    template<typename Family> RenderStageStatus installFamily(Ref<Family>&& family, std::optional<RenderStageKind> kind = std::nullopt)
    {
        static_assert(std::is_base_of_v<RenderStageClient, Family>);
        RenderStageFamilyLifecycle* lifecycle = nullptr;
        if constexpr (std::is_base_of_v<RenderStageFamilyLifecycle, Family>)
            lifecycle = family.ptr();
        return installFamilyImpl(&renderStageFamilyKey<Family>, std::move(family), kind, lifecycle);
    }
    // Bind once at renderer creation. Cache the typed handle and a weak context;
    // execution checks context/capability, then calls the stable slot directly.
    template<typename Family> RenderStageFamilyHandle<Family> family()
    {
        static_assert(std::is_base_of_v<RenderStageClient, Family>);
        return { *this, familySlot(&renderStageFamilyKey<Family>) };
    }
    bool isActive() const;
    bool isExecuting() const;
    RenderStageStatus beginExecution(RenderStageKind);
    void endExecution();
    RenderStageStatus attachRenderer(RenderObject&);
    void detachRenderer(RenderObject&);
    RenderStageStatus attachLayout(RenderObject&, Ref<LayoutAttachment>&&);
    LayoutAttachment* layoutAttachment(const RenderObject&) const;
    void detachLayout(RenderObject&);
    // Owner calls shutdown before its Document/tree dies. Idempotent. Removes
    // lookups first, then callbacks/attachments, then clients and family tables.
    void shutdown();
private:
    template<typename> friend class RenderStageFamilyHandle;
    RenderStageStatus use(RenderStageKind);
    RenderStageServices();
    RenderStageStatus installFamilyImpl(const void* typeKey, Ref<RenderStageClient>&&, std::optional<RenderStageKind>, RenderStageFamilyLifecycle*);
    void notifyFamilyDetach(RenderObject&, std::optional<RenderStageKind>);
    Ref<RenderStageFamilySlot> familySlot(const void* typeKey);
    class State;
    std::unique_ptr<State> m_state;
};

template<typename Family> RenderStageFamilyHandle<Family>::RenderStageFamilyHandle(RenderStageServices& services, Ref<RenderStageFamilySlot>&& slot)
    : m_services(services), m_slot(std::move(slot)) { }
template<typename Family> Family* RenderStageFamilyHandle<Family>::get() const
{
    if (!m_services || !m_services->isActive()) return nullptr;
    if (auto kind = m_slot->kind(); kind && m_services->use(*kind) != RenderStageStatus::Ok) return nullptr;
    return static_cast<Family*>(m_slot->client());
}

// These RAII bindings own no renderer or Document reference. Their lifetimes
// must end before those identities die. No A1/A2/V member is needed to use them.
class RenderTreeStageScope final {
public:
    RenderTreeStageScope(Document&, Ref<RenderStageServices>&&);
    ~RenderTreeStageScope();
    RenderTreeStageScope(const RenderTreeStageScope&) = delete;
    RenderTreeStageScope& operator=(const RenderTreeStageScope&) = delete;
    RenderStageServices& services() const { return m_services.get(); }
private:
    Document* m_document;
    Ref<RenderStageServices> m_services;
};
class RenderStageRendererBinding final {
public:
    RenderStageRendererBinding(RenderStageServices&, RenderObject&);
    ~RenderStageRendererBinding();
    RenderStageRendererBinding(const RenderStageRendererBinding&) = delete;
    RenderStageRendererBinding& operator=(const RenderStageRendererBinding&) = delete;
private:
    WeakPtr<RenderStageServices> m_services;
    RenderObject* m_renderer;
};
class RenderStageExecutionScope final {
public:
    RenderStageExecutionScope(RenderStageServices&, RenderStageKind);
    ~RenderStageExecutionScope();
    RenderStageExecutionScope(const RenderStageExecutionScope&) = delete;
    RenderStageExecutionScope& operator=(const RenderStageExecutionScope&) = delete;
    RenderStageStatus status() const { return m_status; }
private:
    Ref<RenderStageServices> m_services;
    RenderStageStatus m_status;
};
// P0 bootstrap hooks called by RenderObject's normal creation/destruction path.
// With no upper installer registered (native use), they bind a renderer only when
// its document has a context (RenderTreeStageScope). The first
// integrated renderer creates a shared context for its Document; the last
// renderer removes document lookup and shuts it down. No Document reference is
// retained, and detach runs before derived renderer destruction.
void attachIntegratedRenderStageServices(Document&, RenderObject&);
void detachIntegratedRenderStageServices(RenderObject&);
RenderStageServices* renderStageServices(const Document&);
RenderStageServices* renderStageServices(const RenderObject&);

// True while the renderer's context has never had a layout (paint) service: a tree that is only built, read and edited. An
// operation that only keeps the stage's state in step with the tree then has nothing to do. False once the service was
// installed, also after it was detached: from then on the stage keeps state in the renderers, and an operation that needs it
// without the service stops. Compositing is part of the paint service here.
bool layoutServiceNeverInstalled(const RenderObject&);
bool paintServiceNeverInstalled(const RenderObject&);

// Only the upper registrar registers installers. Native callers create a bare
// context and explicitly attach services. Each installer creates per-tree state.
using IntegratedRenderStageInstaller = void (*)(RenderStageServices&, Document&);
void registerIntegratedRenderStageInstaller(IntegratedRenderStageInstaller);
Ref<RenderStageServices> createIntegratedRenderStageServices(Document&);
} // namespace WebCore
