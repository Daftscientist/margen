// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebCore's render stage contract (rendering/stage/RenderStageServices.{h,cpp}), for the Rust API in src/lib.rs.
//
// RenderStageServices is the per-tree switchboard between the render tree and the stages that work on it (layout, paint,
// compositing, invalidation, control metrics). The render tree installs one client per stage, binds its renderers, and asks
// before each stage runs whether that stage is present, busy or detached. This file exposes that contract with small probe
// clients, so the real native code can be driven and observed without a Document, a renderer, a layout engine or a painter.
//
// Identities. RenderStageServices.cpp never dereferences a Document or a RenderObject: it only uses their addresses as keys
// (the document and renderer registries at RenderStageServices.cpp:20-31, the per-tree renderer set and attachment map at
// :81-82) and passes the references on to the installed clients. So a renderer or document here is an opaque token: a small
// aligned block whose address stands in for the object, passed as RenderObject& or Document&. The probe clients below
// turn the reference straight back into its token and never touch the object either. If the stage code ever starts reading
// renderer or document state, these tokens stop being valid and this file must change with it.
//
// Threading. The Rust side calls every entry point on the process's engine thread (margen_wtf::engine), where the render
// tree will live next to the DOM. The native registries are process-global and not thread-safe, so every entry point also
// holds one recursive lock (recursive because client callbacks may call back in), which keeps other callers of this C ABI
// safe on threads of their own.
//
// Statuses and kinds cross the boundary as the uint8_t values of RenderStageStatus and RenderStageKind; the static_asserts
// below pin them, and src/lib.rs mirrors them.

#include "config.h"
#include "LayoutAttachment.h"
#include "RenderCompositingClient.h"
#include "RenderControlMetrics.h"
#include "RenderInvalidationClient.h"
#include "RenderLayoutClient.h"
#include "RenderPaintClient.h"
#include "RenderStageServices.h"
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>
#include <wtf/Noncopyable.h>
#include <wtf/RefCounted.h>
#include <wtf/WeakPtr.h>

// The handles of margen/rendertree.h are these engine objects (ProbeFamily is defined below).
namespace {
class ProbeFamily;
}
#define MARGEN_RENDERTREE_HANDLE_TYPES
typedef WebCore::RenderStageServices margen_stage_services;
typedef WTF::WeakPtr<WebCore::RenderStageServices> margen_stage_weak_services;
typedef WebCore::RenderStageFamilyHandle<ProbeFamily> margen_stage_family_handle;
typedef WebCore::RenderStageExecutionScope margen_stage_execution;
typedef WebCore::RenderTreeStageScope margen_stage_tree_scope;
typedef WebCore::RenderStageRendererBinding margen_stage_binding;
#include <margen/rendertree.h>

// Every C function defined here is declared in margen/rendertree.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

static_assert(static_cast<uint8_t>(RenderStageStatus::Ok) == 0);
static_assert(static_cast<uint8_t>(RenderStageStatus::MissingLayout) == 1);
static_assert(static_cast<uint8_t>(RenderStageStatus::MissingPaint) == 2);
static_assert(static_cast<uint8_t>(RenderStageStatus::MissingCompositing) == 3);
static_assert(static_cast<uint8_t>(RenderStageStatus::MissingInvalidation) == 4);
static_assert(static_cast<uint8_t>(RenderStageStatus::MissingControlMetrics) == 5);
static_assert(static_cast<uint8_t>(RenderStageStatus::NeedsLayout) == 6);
static_assert(static_cast<uint8_t>(RenderStageStatus::Busy) == 7);
static_assert(static_cast<uint8_t>(RenderStageStatus::Detached) == 8);
static_assert(static_cast<uint8_t>(RenderStageStatus::InvalidArgument) == 9);
static_assert(static_cast<uint8_t>(RenderStageKind::Layout) == 0);
static_assert(static_cast<uint8_t>(RenderStageKind::Paint) == 1);
static_assert(static_cast<uint8_t>(RenderStageKind::Compositing) == 2);
static_assert(static_cast<uint8_t>(RenderStageKind::Invalidation) == 3);
static_assert(static_cast<uint8_t>(RenderStageKind::ControlMetrics) == 4);

// The opaque identities (see "Identities" above). Their storage is never read or written; only the address matters.
struct margen_stage_renderer {
    alignas(std::max_align_t) unsigned char identity[alignof(std::max_align_t)];
};
struct margen_stage_document {
    alignas(std::max_align_t) unsigned char identity[alignof(std::max_align_t)];
};

namespace {

std::unique_lock<std::recursive_mutex> lockStage()
{
    static std::recursive_mutex lock;
    return std::unique_lock { lock };
}

// Token <-> identity. Only addresses are converted; nothing is read through the resulting references (see "Identities").
RenderObject& asRenderer(margen_stage_renderer* token) { return *reinterpret_cast<RenderObject*>(token->identity); }
RenderElement& asRenderElement(margen_stage_renderer* token) { return *reinterpret_cast<RenderElement*>(token->identity); }
Document& asDocument(margen_stage_document* token) { return *reinterpret_cast<Document*>(token->identity); }
margen_stage_renderer* tokenFor(const RenderObject& renderer) { return reinterpret_cast<margen_stage_renderer*>(const_cast<RenderObject*>(&renderer)); }
margen_stage_renderer* tokenFor(const RenderElement& renderer) { return reinterpret_cast<margen_stage_renderer*>(const_cast<RenderElement*>(&renderer)); }
margen_stage_document* tokenFor(Document& document) { return reinterpret_cast<margen_stage_document*>(&document); }

RenderStageKind stageKind(uint8_t raw)
{
    RELEASE_ASSERT(raw <= static_cast<uint8_t>(RenderStageKind::ControlMetrics));
    return static_cast<RenderStageKind>(raw);
}
std::optional<RenderStageKind> optionalKind(bool gated, uint8_t raw)
{
    if (!gated)
        return std::nullopt;
    return stageKind(raw);
}
uint8_t raw(RenderStageStatus status) { return static_cast<uint8_t>(status); }

// Owns the caller's callbacks for the lifetime of one native client.
class Callbacks {
    WTF_MAKE_NONCOPYABLE(Callbacks);
public:
    explicit Callbacks(const margen_stage_client_callbacks& callbacks) : m_callbacks(callbacks) { }
    ~Callbacks()
    {
        if (m_callbacks.destroy)
            m_callbacks.destroy(m_callbacks.context);
    }
    void run(margen_stage_renderer* renderer) const
    {
        if (m_callbacks.run)
            m_callbacks.run(m_callbacks.context, renderer);
    }
    void willDetachRenderer(margen_stage_renderer* renderer) const
    {
        if (m_callbacks.will_detach_renderer)
            m_callbacks.will_detach_renderer(m_callbacks.context, renderer);
    }
private:
    margen_stage_client_callbacks m_callbacks;
};

// One probe client per stage. Each forwards what it can to the callbacks and answers the rest with a neutral value: a probe
// never creates layout or compositing attachments, has no intrinsic widths and paints nothing.
class LayoutProbe final : public RenderLayoutClient, public RefCounted<LayoutProbe> {
public:
    explicit LayoutProbe(const margen_stage_client_callbacks& callbacks) : m_callbacks(callbacks) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void layout(RenderElement& renderer) final { m_callbacks.run(tokenFor(renderer)); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox&) const final { return { }; }
    RefPtr<LayoutAttachment> createAttachment(RenderObject&) final { return nullptr; }
    void willDetachRenderer(RenderObject& renderer) final { m_callbacks.willDetachRenderer(tokenFor(renderer)); }
private:
    Callbacks m_callbacks;
};

class PaintProbe final : public RenderPaintClient, public RefCounted<PaintProbe> {
public:
    explicit PaintProbe(const margen_stage_client_callbacks& callbacks) : m_callbacks(callbacks) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void paint(RenderElement&, PaintInfo&, const LayoutPoint&) final { }
    void willDetachRenderer(RenderObject& renderer) final { m_callbacks.willDetachRenderer(tokenFor(renderer)); }
private:
    Callbacks m_callbacks;
};

class CompositingProbe final : public RenderCompositingClient, public RefCounted<CompositingProbe> {
public:
    explicit CompositingProbe(const margen_stage_client_callbacks& callbacks) : m_callbacks(callbacks) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    RefPtr<RenderCompositingAttachment> createAttachment(RenderLayer&) final { return nullptr; }
    bool paintsIntoWindow(const RenderLayer&) const final { return false; }
    bool supports3DTransforms() const final { return false; }
    void setNeedsCompositingUpdate(RenderLayer&) final { }
    void willDetachRenderer(RenderObject& renderer) final { m_callbacks.willDetachRenderer(tokenFor(renderer)); }
private:
    Callbacks m_callbacks;
};

class InvalidationProbe final : public RenderInvalidationClient, public RefCounted<InvalidationProbe> {
public:
    explicit InvalidationProbe(const margen_stage_client_callbacks& callbacks) : m_callbacks(callbacks) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void rendererNeedsLayout(RenderObject&) final { }
    void rendererNeedsRepaint(RenderObject&, const LayoutRect&) final { }
    void invalidatePaintCache(const RenderObject&) final { }
    void willDetachRenderer(RenderObject& renderer) final { m_callbacks.willDetachRenderer(tokenFor(renderer)); }
private:
    Callbacks m_callbacks;
};

// RenderControlMetrics has no detach callback; only `destroy` is ever called.
class ControlMetricsProbe final : public RenderControlMetrics, public RefCounted<ControlMetricsProbe> {
public:
    explicit ControlMetricsProbe(const margen_stage_client_callbacks& callbacks) : m_callbacks(callbacks) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    int baselinePosition(const RenderBox&) const final { return 0; }
private:
    Callbacks m_callbacks;
};

// The typed test family of g5_plumbing.cpp: an abstract family interface (the lookup key) and one implementation that counts
// its visits, so two contexts' family tables can be told apart.
class ProbeFamily : public RenderStageClient {
public:
    virtual unsigned visit(RenderObject&) = 0;
};
class Probe final : public ProbeFamily, public RefCounted<Probe> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    unsigned visit(RenderObject&) final { return ++m_count; }
private:
    unsigned m_count { 0 };
};

} // namespace

// A typed family with a lifecycle hook and no base client of its kind (g5_plumbing.cpp's LifecycleFamily). It counts the
// willDetachRenderer calls it hears.
struct margen_stage_lifecycle_probe final : public RenderStageClient, public RenderStageFamilyLifecycle, public RefCounted<margen_stage_lifecycle_probe> {
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++detaches; }
    unsigned detaches { 0 };
};

// What a probe layout attachment saw. It outlives the attachment (the attachment holds a reference to it), so the caller can
// still read the events after the native side destroyed the attachment.
struct margen_stage_attachment_probe final : public RefCounted<margen_stage_attachment_probe> {
    margen_stage_attachment_probe(uint64_t version, bool needsLayout) : publishedGeometryVersion(version), needsLayout(needsLayout) { }
    uint64_t publishedGeometryVersion;
    bool needsLayout;
    std::vector<uint8_t> events;
    WeakPtr<LayoutAttachment> attachment; // the most recent attachment made from this probe
};

namespace {

// g5_plumbing.cpp's ProbeAttachment: records willDetach (and whether the renderer's lookup was already removed) and its own
// destruction, in order.
class ProbeAttachment final : public LayoutAttachment, public RefCounted<ProbeAttachment> {
public:
    explicit ProbeAttachment(margen_stage_attachment_probe& probe) : m_probe(probe) { }
    ~ProbeAttachment() { m_probe->events.push_back(MARGEN_STAGE_EVENT_DESTROYED); }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetach(RenderObject& renderer) final
    {
        m_probe->events.push_back(renderStageServices(renderer) ? MARGEN_STAGE_EVENT_WILL_DETACH_BOUND : MARGEN_STAGE_EVENT_WILL_DETACH_UNBOUND);
    }
    uint64_t publishedGeometryVersion() const final { return m_probe->publishedGeometryVersion; }
    bool needsLayout() const final { return m_probe->needsLayout; }
private:
    Ref<margen_stage_attachment_probe> m_probe;
};

struct Installer {
    margen_stage_installer callback { nullptr };
    void* context { nullptr };
};
Installer& currentInstaller()
{
    static Installer installer;
    return installer;
}
// The one installer this file registers with the native code; it forwards to whatever the caller set last.
void forwardToInstaller(RenderStageServices& services, Document& document)
{
    auto current = currentInstaller();
    if (current.callback)
        current.callback(current.context, &services, tokenFor(document));
}

} // namespace

extern "C" {

// ---- Identities ----

margen_stage_renderer* margen_stage_renderer_create()
{
    return new margen_stage_renderer;
}

// Destroying a renderer unbinds it first, as RenderObject's destruction path does: it leaves an integrated tree (which may shut
// that tree down) and detaches from whichever services still resolve it, so no registry keeps a dangling address.
void margen_stage_renderer_release(margen_stage_renderer* token)
{
    auto locked = lockStage();
    auto& object = asRenderer(token);
    detachIntegratedRenderStageServices(object);
    if (RefPtr services = renderStageServices(object))
        services->detachRenderer(object);
    delete token;
}

margen_stage_document* margen_stage_document_create()
{
    return new margen_stage_document;
}

// A document must outlive every tree that names it (the native contract: scopes and integrated trees keep no reference).
void margen_stage_document_release(margen_stage_document* token)
{
    auto locked = lockStage();
    RELEASE_ASSERT(!renderStageServices(asDocument(token)));
    delete token;
}

// ---- Services: lifetime ----

// Returns a new context holding one reference.
RenderStageServices* margen_stage_services_create()
{
    auto locked = lockStage();
    return &RenderStageServices::create().leakRef();
}

void margen_stage_services_retain(RenderStageServices* services)
{
    auto locked = lockStage();
    services->ref();
}

void margen_stage_services_release(RenderStageServices* services)
{
    auto locked = lockStage();
    services->deref();
}

bool margen_stage_is_active(const RenderStageServices* services)
{
    auto locked = lockStage();
    return services->isActive();
}

void margen_stage_shutdown(RenderStageServices* services)
{
    auto locked = lockStage();
    services->shutdown();
}

RenderStageServices* margen_stage_lookup_document(margen_stage_document* token)
{
    auto locked = lockStage();
    return renderStageServices(asDocument(token));
}

RenderStageServices* margen_stage_lookup_renderer(margen_stage_renderer* token)
{
    auto locked = lockStage();
    return renderStageServices(asRenderer(token));
}

WeakPtr<RenderStageServices>* margen_stage_weak_create(RenderStageServices* services)
{
    auto locked = lockStage();
    return new WeakPtr<RenderStageServices>(*services);
}

bool margen_stage_weak_is_alive(const WeakPtr<RenderStageServices>* weak)
{
    auto locked = lockStage();
    return !!*weak;
}

void margen_stage_weak_release(WeakPtr<RenderStageServices>* weak)
{
    auto locked = lockStage();
    delete weak;
}

// ---- Services: stage clients ----

uint8_t margen_stage_install_layout(RenderStageServices* services, const margen_stage_client_callbacks* callbacks)
{
    auto locked = lockStage();
    return raw(services->installLayout(adoptRef(*new LayoutProbe(*callbacks))));
}

uint8_t margen_stage_install_paint(RenderStageServices* services, const margen_stage_client_callbacks* callbacks)
{
    auto locked = lockStage();
    return raw(services->installPaint(adoptRef(*new PaintProbe(*callbacks))));
}

uint8_t margen_stage_install_compositing(RenderStageServices* services, const margen_stage_client_callbacks* callbacks)
{
    auto locked = lockStage();
    return raw(services->installCompositing(adoptRef(*new CompositingProbe(*callbacks))));
}

uint8_t margen_stage_install_invalidation(RenderStageServices* services, const margen_stage_client_callbacks* callbacks)
{
    auto locked = lockStage();
    return raw(services->installInvalidation(adoptRef(*new InvalidationProbe(*callbacks))));
}

uint8_t margen_stage_install_control_metrics(RenderStageServices* services, const margen_stage_client_callbacks* callbacks)
{
    auto locked = lockStage();
    return raw(services->installControlMetrics(adoptRef(*new ControlMetricsProbe(*callbacks))));
}

uint8_t margen_stage_detach_service(RenderStageServices* services, uint8_t kind)
{
    auto locked = lockStage();
    return raw(services->detachService(stageKind(kind)));
}

uint8_t margen_stage_require(const RenderStageServices* services, uint8_t kind)
{
    auto locked = lockStage();
    return raw(services->require(stageKind(kind)));
}

bool margen_stage_was_detached(const RenderStageServices* services, uint8_t kind)
{
    auto locked = lockStage();
    return services->wasDetached(stageKind(kind));
}

// Calls the installed layout client's layout() on `renderer`, the way the render tree runs layout. Getting the client marks the
// layout service used. Returns MissingLayout (or Detached) when there is no client to call.
uint8_t margen_stage_run_layout(RenderStageServices* services, margen_stage_renderer* token)
{
    auto locked = lockStage();
    auto* client = services->layout();
    if (!client)
        return raw(services->require(RenderStageKind::Layout));
    client->layout(asRenderElement(token));
    return raw(RenderStageStatus::Ok);
}

// ---- Services: renderers and layout attachments ----

uint8_t margen_stage_attach_renderer(RenderStageServices* services, margen_stage_renderer* token)
{
    auto locked = lockStage();
    return raw(services->attachRenderer(asRenderer(token)));
}

// Aborts (RELEASE_ASSERT) while a stage of this context is executing.
void margen_stage_detach_renderer(RenderStageServices* services, margen_stage_renderer* token)
{
    auto locked = lockStage();
    services->detachRenderer(asRenderer(token));
}

// Attaches a new probe attachment, recording into `probe`, to a renderer bound to `services`.
uint8_t margen_stage_attach_layout(RenderStageServices* services, margen_stage_renderer* token, margen_stage_attachment_probe* probe)
{
    auto locked = lockStage();
    auto attachment = adoptRef(*new ProbeAttachment(*probe));
    probe->attachment = attachment.get();
    return raw(services->attachLayout(asRenderer(token), WTF::move(attachment)));
}

// Reads the renderer's layout attachment. Returns false when it has none.
bool margen_stage_layout_attachment(const RenderStageServices* services, margen_stage_renderer* token, uint64_t* publishedGeometryVersion, bool* needsLayout)
{
    auto locked = lockStage();
    auto* attachment = services->layoutAttachment(asRenderer(token));
    if (!attachment)
        return false;
    *publishedGeometryVersion = attachment->publishedGeometryVersion();
    *needsLayout = attachment->needsLayout();
    return true;
}

// Aborts (RELEASE_ASSERT) while a stage of this context is executing.
void margen_stage_detach_layout(RenderStageServices* services, margen_stage_renderer* token)
{
    auto locked = lockStage();
    services->detachLayout(asRenderer(token));
}

margen_stage_attachment_probe* margen_stage_attachment_probe_create(uint64_t publishedGeometryVersion, bool needsLayout)
{
    return &adoptRef(*new margen_stage_attachment_probe(publishedGeometryVersion, needsLayout)).leakRef();
}

void margen_stage_attachment_probe_release(margen_stage_attachment_probe* probe)
{
    auto locked = lockStage();
    probe->deref();
}

// Copies up to `capacity` events into `out` and returns how many were recorded in total.
size_t margen_stage_attachment_probe_events(const margen_stage_attachment_probe* probe, uint8_t* out, size_t capacity)
{
    auto locked = lockStage();
    for (size_t i = 0; i < probe->events.size() && i < capacity; ++i)
        out[i] = probe->events[i];
    return probe->events.size();
}

// True while the most recent attachment made from this probe is alive (its WeakPtr is not cleared).
bool margen_stage_attachment_probe_is_alive(const margen_stage_attachment_probe* probe)
{
    auto locked = lockStage();
    return !!probe->attachment;
}

// ---- Services: typed families ----

// Installs a fresh counting Probe as ProbeFamily, optionally gated on a stage kind (`gated`, `kind`).
uint8_t margen_stage_install_probe_family(RenderStageServices* services, bool gated, uint8_t kind)
{
    auto locked = lockStage();
    return raw(services->installFamily<ProbeFamily>(adoptRef(*new Probe), optionalKind(gated, kind)));
}

// Looks up the ProbeFamily slot and returns a cached handle to it (valid even before the family is installed).
RenderStageFamilyHandle<ProbeFamily>* margen_stage_probe_family(RenderStageServices* services)
{
    auto locked = lockStage();
    return new RenderStageFamilyHandle<ProbeFamily>(services->family<ProbeFamily>());
}

void margen_stage_family_handle_release(RenderStageFamilyHandle<ProbeFamily>* handle)
{
    auto locked = lockStage();
    delete handle;
}

// The handle's operator bool: whether its family is usable now. For a capability-gated family this marks that capability used,
// as every native use of the handle does.
bool margen_stage_family_handle_is_usable(const RenderStageFamilyHandle<ProbeFamily>* handle)
{
    auto locked = lockStage();
    return static_cast<bool>(*handle);
}

// Calls visit(renderer) on the family through the handle. Returns false (and leaves *count alone) when the handle is unusable.
bool margen_stage_family_handle_visit(const RenderStageFamilyHandle<ProbeFamily>* handle, margen_stage_renderer* token, uint32_t* count)
{
    auto locked = lockStage();
    auto* family = handle->get();
    if (!family)
        return false;
    *count = family->visit(asRenderer(token));
    return true;
}

margen_stage_lifecycle_probe* margen_stage_lifecycle_probe_create()
{
    return &adoptRef(*new margen_stage_lifecycle_probe).leakRef();
}

void margen_stage_lifecycle_probe_release(margen_stage_lifecycle_probe* probe)
{
    auto locked = lockStage();
    probe->deref();
}

uint32_t margen_stage_lifecycle_probe_detaches(const margen_stage_lifecycle_probe* probe)
{
    auto locked = lockStage();
    return probe->detaches;
}

uint8_t margen_stage_install_lifecycle_family(RenderStageServices* services, margen_stage_lifecycle_probe* probe, bool gated, uint8_t kind)
{
    auto locked = lockStage();
    return raw(services->installFamily<margen_stage_lifecycle_probe>(Ref { *probe }, optionalKind(gated, kind)));
}

// ---- Scopes ----

// A RenderStageExecutionScope on the heap: begins executing `kind` now, ends when released (only if it began).
RenderStageExecutionScope* margen_stage_execution_begin(RenderStageServices* services, uint8_t kind)
{
    auto locked = lockStage();
    return new RenderStageExecutionScope(*services, stageKind(kind));
}

uint8_t margen_stage_execution_status(const RenderStageExecutionScope* scope)
{
    auto locked = lockStage();
    return raw(scope->status());
}

bool margen_stage_is_executing(const RenderStageServices* services)
{
    auto locked = lockStage();
    return services->isExecuting();
}

void margen_stage_execution_end(RenderStageExecutionScope* scope)
{
    auto locked = lockStage();
    delete scope;
}

// A RenderTreeStageScope: binds `document` to `services` until released, then shuts `services` down. Returns null instead of
// asserting when the native preconditions do not hold (services inactive, or the document already bound).
RenderTreeStageScope* margen_stage_tree_scope_begin(margen_stage_document* token, RenderStageServices* services)
{
    auto locked = lockStage();
    if (!services->isActive() || renderStageServices(asDocument(token)))
        return nullptr;
    return new RenderTreeStageScope(asDocument(token), Ref { *services });
}

void margen_stage_tree_scope_end(RenderTreeStageScope* scope)
{
    auto locked = lockStage();
    delete scope;
}

// A RenderStageRendererBinding: binds `renderer` to `services` until released. Returns null instead of asserting when the native
// precondition does not hold (services inactive, or the renderer already bound).
RenderStageRendererBinding* margen_stage_binding_begin(RenderStageServices* services, margen_stage_renderer* token)
{
    auto locked = lockStage();
    if (!services->isActive() || renderStageServices(asRenderer(token)))
        return nullptr;
    return new RenderStageRendererBinding(*services, asRenderer(token));
}

void margen_stage_binding_end(RenderStageRendererBinding* binding)
{
    auto locked = lockStage();
    delete binding;
}

// ---- Integrated trees ----

// Sets (or, with a null callback, clears) the installer run for every new integrated tree. The native code has no way to
// unregister an installer, so the first non-null call registers a forwarding installer for the rest of the process: after it,
// attachIntegratedRenderStageServices creates integrated trees even while the callback is cleared.
void margen_stage_set_integrated_installer(margen_stage_installer callback, void* context)
{
    auto locked = lockStage();
    static bool registered = false;
    if (callback && !registered) {
        registerIntegratedRenderStageInstaller(forwardToInstaller);
        registered = true;
    }
    currentInstaller() = { callback, context };
}

// Returns a new context, with one reference, after running the registered installers on it.
RenderStageServices* margen_stage_create_integrated(margen_stage_document* token)
{
    auto locked = lockStage();
    return &createIntegratedRenderStageServices(asDocument(token)).leakRef();
}

// The render tree's creation hook: binds the renderer to its document's integrated tree, creating that tree on first use. A
// no-op while no installer is registered.
void margen_stage_attach_integrated(margen_stage_document* document, margen_stage_renderer* renderer)
{
    auto locked = lockStage();
    attachIntegratedRenderStageServices(asDocument(document), asRenderer(renderer));
}

// The render tree's destruction hook: unbinds the renderer; the last renderer of an integrated tree shuts it down.
void margen_stage_detach_integrated(margen_stage_renderer* renderer)
{
    auto locked = lockStage();
    detachIntegratedRenderStageServices(asRenderer(renderer));
}

} // extern "C"
