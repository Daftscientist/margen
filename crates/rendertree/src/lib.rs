//! WebKit's render tree, starting with its stage contract: the per-tree switchboard between the render tree and the stages that
//! work on it (layout, paint, compositing, invalidation and control metrics).
//!
//! This is version 0 of the crate. It holds one translation unit, `rendering/stage/RenderStageServices.cpp`, with its headers; the
//! renderer classes themselves come later. The contract lets the render tree exist and be inspected with any stage missing: a tree
//! without layout reports [`Status::MissingLayout`] instead of pulling in a layout engine.
//!
//! The Rust API drives the real native code through `shim/rendertree_ffi.cpp`. Renderers and documents are opaque identities
//! ([`Renderer`], [`Document`]): the stage code only uses their addresses as keys. Stage clients are probes: a [`StageClient`] for
//! each stage, a counting typed family ([`StageServices::install_probe_family`]), a lifecycle family ([`LifecycleProbe`]) and a
//! layout attachment that records what happens to it ([`AttachmentProbe`]).
//!
//! ```
//! use rendertree::{Renderer, StageKind, StageServices, Status};
//!
//! let services = StageServices::new();
//! // No stage is installed: the tree can exist, but layout cannot run.
//! assert_eq!(services.require(StageKind::Layout), Status::MissingLayout);
//!
//! let renderer = Renderer::new();
//! assert_eq!(services.attach_renderer(&renderer), Status::Ok);
//! assert_eq!(renderer.bound_services(), Some(services.id()));
//!
//! // A layout client arriving later fills the slot.
//! struct Layout;
//! impl rendertree::StageClient for Layout {}
//! assert_eq!(services.install_layout(Layout), Status::Ok);
//! assert_eq!(services.require(StageKind::Layout), Status::Ok);
//! ```
//!
//! Threading: the native registries are process-global; the shim serialises every call, so trees on different threads are
//! independent. Every handle here stays on the thread that created it (none is `Send` or `Sync`).
//!
//! Native contract violations abort the process (WebKit's `RELEASE_ASSERT`) rather than returning an error: detaching a renderer
//! or a layout attachment while a stage of its tree is executing, and dropping a [`Document`] while a tree still names it. A
//! panic inside a [`StageClient`] callback also aborts, because it would unwind through C++.

use std::cell::Cell;
use std::ffi::c_void;
use std::marker::PhantomData;
use std::ptr::NonNull;

// The stage code needs WTF; cssparse carries the WebCore configuration headers it is compiled against. Make sure both static
// libraries are part of the link.
extern crate cssparse;
extern crate margen_wtf;

mod ffi {
    use std::ffi::c_void;

    #[repr(C)]
    pub struct Renderer {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct Document {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct Services {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct WeakServices {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct FamilyHandle {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct LifecycleProbe {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct AttachmentProbe {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct Execution {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct TreeScope {
        _private: [u8; 0],
    }
    #[repr(C)]
    pub struct Binding {
        _private: [u8; 0],
    }

    /// Layout must match `MargenStageClientCallbacks` in shim/rendertree_ffi.cpp.
    #[repr(C)]
    pub struct ClientCallbacks {
        pub context: *mut c_void,
        pub run: Option<unsafe extern "C" fn(*mut c_void, *mut Renderer)>,
        pub will_detach_renderer: Option<unsafe extern "C" fn(*mut c_void, *mut Renderer)>,
        pub destroy: Option<unsafe extern "C" fn(*mut c_void)>,
    }

    pub type Installer = unsafe extern "C" fn(*mut c_void, *mut Services, *mut Document);

    pub const EVENT_WILL_DETACH_UNBOUND: u8 = 1;
    pub const EVENT_DESTROYED: u8 = 2;
    pub const EVENT_WILL_DETACH_BOUND: u8 = 3;

    extern "C" {
        pub fn margen_stage_renderer_create() -> *mut Renderer;
        pub fn margen_stage_renderer_release(renderer: *mut Renderer);
        pub fn margen_stage_document_create() -> *mut Document;
        pub fn margen_stage_document_release(document: *mut Document);

        pub fn margen_stage_services_create() -> *mut Services;
        pub fn margen_stage_services_retain(services: *mut Services);
        pub fn margen_stage_services_release(services: *mut Services);
        pub fn margen_stage_is_active(services: *const Services) -> bool;
        pub fn margen_stage_shutdown(services: *mut Services);
        pub fn margen_stage_lookup_document(document: *mut Document) -> *mut Services;
        pub fn margen_stage_lookup_renderer(renderer: *mut Renderer) -> *mut Services;
        pub fn margen_stage_weak_create(services: *mut Services) -> *mut WeakServices;
        pub fn margen_stage_weak_is_alive(weak: *const WeakServices) -> bool;
        pub fn margen_stage_weak_release(weak: *mut WeakServices);

        pub fn margen_stage_install_layout(services: *mut Services, callbacks: *const ClientCallbacks) -> u8;
        pub fn margen_stage_install_paint(services: *mut Services, callbacks: *const ClientCallbacks) -> u8;
        pub fn margen_stage_install_compositing(services: *mut Services, callbacks: *const ClientCallbacks) -> u8;
        pub fn margen_stage_install_invalidation(services: *mut Services, callbacks: *const ClientCallbacks) -> u8;
        pub fn margen_stage_install_control_metrics(services: *mut Services, callbacks: *const ClientCallbacks) -> u8;
        pub fn margen_stage_detach_service(services: *mut Services, kind: u8) -> u8;
        pub fn margen_stage_require(services: *const Services, kind: u8) -> u8;
        pub fn margen_stage_was_detached(services: *const Services, kind: u8) -> bool;
        pub fn margen_stage_run_layout(services: *mut Services, renderer: *mut Renderer) -> u8;

        pub fn margen_stage_attach_renderer(services: *mut Services, renderer: *mut Renderer) -> u8;
        pub fn margen_stage_detach_renderer(services: *mut Services, renderer: *mut Renderer);
        pub fn margen_stage_attach_layout(services: *mut Services, renderer: *mut Renderer, probe: *mut AttachmentProbe) -> u8;
        pub fn margen_stage_layout_attachment(
            services: *const Services,
            renderer: *mut Renderer,
            version: *mut u64,
            needs_layout: *mut bool,
        ) -> bool;
        pub fn margen_stage_detach_layout(services: *mut Services, renderer: *mut Renderer);
        pub fn margen_stage_attachment_probe_create(version: u64, needs_layout: bool) -> *mut AttachmentProbe;
        pub fn margen_stage_attachment_probe_release(probe: *mut AttachmentProbe);
        pub fn margen_stage_attachment_probe_events(probe: *const AttachmentProbe, out: *mut u8, capacity: usize) -> usize;
        pub fn margen_stage_attachment_probe_is_alive(probe: *const AttachmentProbe) -> bool;

        pub fn margen_stage_install_probe_family(services: *mut Services, gated: bool, kind: u8) -> u8;
        pub fn margen_stage_probe_family(services: *mut Services) -> *mut FamilyHandle;
        pub fn margen_stage_family_handle_release(handle: *mut FamilyHandle);
        pub fn margen_stage_family_handle_is_usable(handle: *const FamilyHandle) -> bool;
        pub fn margen_stage_family_handle_visit(handle: *const FamilyHandle, renderer: *mut Renderer, count: *mut u32) -> bool;
        pub fn margen_stage_lifecycle_probe_create() -> *mut LifecycleProbe;
        pub fn margen_stage_lifecycle_probe_release(probe: *mut LifecycleProbe);
        pub fn margen_stage_lifecycle_probe_detaches(probe: *const LifecycleProbe) -> u32;
        pub fn margen_stage_install_lifecycle_family(services: *mut Services, probe: *mut LifecycleProbe, gated: bool, kind: u8) -> u8;

        pub fn margen_stage_execution_begin(services: *mut Services, kind: u8) -> *mut Execution;
        pub fn margen_stage_execution_status(scope: *const Execution) -> u8;
        pub fn margen_stage_execution_end(scope: *mut Execution);
        pub fn margen_stage_is_executing(services: *const Services) -> bool;
        pub fn margen_stage_tree_scope_begin(document: *mut Document, services: *mut Services) -> *mut TreeScope;
        pub fn margen_stage_tree_scope_end(scope: *mut TreeScope);
        pub fn margen_stage_binding_begin(services: *mut Services, renderer: *mut Renderer) -> *mut Binding;
        pub fn margen_stage_binding_end(binding: *mut Binding);

        pub fn margen_stage_set_integrated_installer(callback: Option<Installer>, context: *mut c_void);
        pub fn margen_stage_create_integrated(document: *mut Document) -> *mut Services;
        pub fn margen_stage_attach_integrated(document: *mut Document, renderer: *mut Renderer);
        pub fn margen_stage_detach_integrated(renderer: *mut Renderer);
    }
}

/// Makes a type neither `Send` nor `Sync`: native stage objects stay on the thread that created them.
type NotThreadSafe = PhantomData<*mut ()>;

/// The result of a stage operation. Mirrors WebCore's `RenderStageStatus` value for value.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum Status {
    Ok = 0,
    /// No layout client is installed.
    MissingLayout = 1,
    /// No paint client is installed.
    MissingPaint = 2,
    /// No compositing client is installed.
    MissingCompositing = 3,
    /// No invalidation client is installed.
    MissingInvalidation = 4,
    /// No control-metrics client is installed.
    MissingControlMetrics = 5,
    /// Geometry is stale until layout runs.
    NeedsLayout = 6,
    /// Refused because of the current state: the slot is taken, the service was already used, or a stage is executing.
    Busy = 7,
    /// The services were shut down.
    Detached = 8,
    /// An argument does not belong to this tree (for example, a renderer that is not bound to it).
    InvalidArgument = 9,
}

impl Status {
    fn from_raw(raw: u8) -> Status {
        match raw {
            0 => Status::Ok,
            1 => Status::MissingLayout,
            2 => Status::MissingPaint,
            3 => Status::MissingCompositing,
            4 => Status::MissingInvalidation,
            5 => Status::MissingControlMetrics,
            6 => Status::NeedsLayout,
            7 => Status::Busy,
            8 => Status::Detached,
            9 => Status::InvalidArgument,
            _ => panic!("unknown RenderStageStatus {raw}"),
        }
    }
}

/// A stage of the rendering pipeline. Mirrors WebCore's `RenderStageKind`.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum StageKind {
    Layout = 0,
    Paint = 1,
    Compositing = 2,
    Invalidation = 3,
    ControlMetrics = 4,
}

/// `(gated, kind)` as the shim takes an optional stage kind.
fn optional_kind(kind: Option<StageKind>) -> (bool, u8) {
    match kind {
        Some(kind) => (true, kind as u8),
        None => (false, 0),
    }
}

/// The identity of a [`Renderer`], as stage callbacks report it. Compare it with [`Renderer::id`].
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct RendererId(usize);

/// The identity of a [`Document`], as an integrated installer receives it. Compare it with [`Document::id`].
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct DocumentId(usize);

/// The identity of a set of [`StageServices`], as lookups return it. Compare it with [`StageServices::id`].
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct ServicesId(usize);

/// A renderer identity. The stage contract never looks inside a renderer, so v0 renderers are opaque tokens.
///
/// Dropping a renderer unbinds it from any services it is still bound to, as a real renderer's destruction does.
pub struct Renderer {
    raw: NonNull<ffi::Renderer>,
    _thread: NotThreadSafe,
}

impl Renderer {
    pub fn new() -> Renderer {
        // SAFETY: the shim returns a fresh, non-null token that this value owns.
        let raw = unsafe { ffi::margen_stage_renderer_create() };
        Renderer { raw: NonNull::new(raw).expect("renderer token"), _thread: PhantomData }
    }

    pub fn id(&self) -> RendererId {
        RendererId(self.raw.as_ptr() as usize)
    }

    /// The services this renderer is bound to, if they are active (`renderStageServices(renderer)`).
    pub fn bound_services(&self) -> Option<ServicesId> {
        // SAFETY: the token is alive for as long as `self`.
        let services = unsafe { ffi::margen_stage_lookup_renderer(self.raw.as_ptr()) };
        (!services.is_null()).then(|| ServicesId(services as usize))
    }
}

impl Default for Renderer {
    fn default() -> Self {
        Renderer::new()
    }
}

impl Drop for Renderer {
    fn drop(&mut self) {
        // SAFETY: the token was created by the shim and is released once.
        unsafe { ffi::margen_stage_renderer_release(self.raw.as_ptr()) }
    }
}

/// A document identity. Like [`Renderer`], an opaque token: the stage contract only uses its address.
///
/// A document must outlive every [`TreeScope`] and integrated tree that names it; dropping it earlier aborts.
pub struct Document {
    raw: NonNull<ffi::Document>,
    _thread: NotThreadSafe,
}

impl Document {
    pub fn new() -> Document {
        // SAFETY: the shim returns a fresh, non-null token that this value owns.
        let raw = unsafe { ffi::margen_stage_document_create() };
        Document { raw: NonNull::new(raw).expect("document token"), _thread: PhantomData }
    }

    pub fn id(&self) -> DocumentId {
        DocumentId(self.raw.as_ptr() as usize)
    }

    /// The services this document is bound to, if they are active (`renderStageServices(document)`).
    pub fn bound_services(&self) -> Option<ServicesId> {
        // SAFETY: the token is alive for as long as `self`.
        let services = unsafe { ffi::margen_stage_lookup_document(self.raw.as_ptr()) };
        (!services.is_null()).then(|| ServicesId(services as usize))
    }
}

impl Default for Document {
    fn default() -> Self {
        Document::new()
    }
}

impl Drop for Document {
    fn drop(&mut self) {
        // SAFETY: the token was created by the shim and is released once.
        unsafe { ffi::margen_stage_document_release(self.raw.as_ptr()) }
    }
}

/// A stage client implemented in Rust. The shim wraps it in a native client of the stage it is installed for.
///
/// Callbacks run synchronously inside the native call that triggers them and may call back into this crate, so they take
/// `&self`; keep state in [`Cell`]s or similar.
pub trait StageClient {
    /// The stage's main operation, for the stages where it needs no engine type. Today only layout calls it
    /// ([`StageServices::run_layout`]).
    fn layout(&self, _renderer: RendererId) {}

    /// `willDetachRenderer`: the renderer is leaving this client's tree, or this client is being detached from it. Control
    /// metrics clients have no such callback.
    fn will_detach_renderer(&self, _renderer: RendererId) {}
}

/// A [`StageClient`] that counts its callbacks.
#[derive(Clone, Default)]
pub struct CountingClient {
    pub layouts: std::rc::Rc<Cell<u32>>,
    pub detaches: std::rc::Rc<Cell<u32>>,
}

impl StageClient for CountingClient {
    fn layout(&self, _renderer: RendererId) {
        self.layouts.set(self.layouts.get() + 1);
    }

    fn will_detach_renderer(&self, _renderer: RendererId) {
        self.detaches.set(self.detaches.get() + 1);
    }
}

unsafe extern "C" fn client_layout(context: *mut c_void, renderer: *mut ffi::Renderer) {
    // SAFETY: `context` is the `Box<Box<dyn StageClient>>` made by `callbacks`, alive until `client_destroy`.
    let client = unsafe { &*(context as *const Box<dyn StageClient>) };
    client.layout(RendererId(renderer as usize));
}

unsafe extern "C" fn client_will_detach_renderer(context: *mut c_void, renderer: *mut ffi::Renderer) {
    // SAFETY: as in `client_layout`.
    let client = unsafe { &*(context as *const Box<dyn StageClient>) };
    client.will_detach_renderer(RendererId(renderer as usize));
}

unsafe extern "C" fn client_destroy(context: *mut c_void) {
    // SAFETY: the native client calls this exactly once, when it is destroyed; nothing uses `context` afterwards.
    drop(unsafe { Box::from_raw(context as *mut Box<dyn StageClient>) });
}

/// Hands `client` to the shim. Ownership passes to the native client, which frees it through `client_destroy`.
fn callbacks(client: impl StageClient + 'static) -> ffi::ClientCallbacks {
    let boxed: Box<Box<dyn StageClient>> = Box::new(Box::new(client));
    ffi::ClientCallbacks {
        context: Box::into_raw(boxed) as *mut c_void,
        run: Some(client_layout),
        will_detach_renderer: Some(client_will_detach_renderer),
        destroy: Some(client_destroy),
    }
}

/// One render tree's stage services (`WebCore::RenderStageServices`): which stage clients are installed, which renderers are bound,
/// their layout attachments, and the typed family tables. A reference-counted handle: clones share the same services.
pub struct StageServices {
    raw: NonNull<ffi::Services>,
    _thread: NotThreadSafe,
}

impl StageServices {
    /// A bare context: nothing installed, nothing bound (`RenderStageServices::create()`).
    pub fn new() -> StageServices {
        // SAFETY: the shim returns a new context holding one reference, which this handle owns.
        let raw = unsafe { ffi::margen_stage_services_create() };
        StageServices { raw: NonNull::new(raw).expect("stage services"), _thread: PhantomData }
    }

    /// Takes a new reference to services the shim handed out.
    ///
    /// # Safety
    /// `raw` must point to live services.
    unsafe fn retain(raw: *mut ffi::Services) -> StageServices {
        // SAFETY: the caller guarantees `raw` is live; the new reference is released in Drop.
        unsafe { ffi::margen_stage_services_retain(raw) };
        StageServices { raw: NonNull::new(raw).expect("stage services"), _thread: PhantomData }
    }

    fn ptr(&self) -> *mut ffi::Services {
        self.raw.as_ptr()
    }

    pub fn id(&self) -> ServicesId {
        ServicesId(self.ptr() as usize)
    }

    /// False once [`shutdown`](Self::shutdown) ran (directly, or when a [`TreeScope`] ended).
    pub fn is_active(&self) -> bool {
        // SAFETY (this and every method below): `self` holds a reference, so the services are alive.
        unsafe { ffi::margen_stage_is_active(self.ptr()) }
    }

    /// Installs a layout client. [`Status::Busy`] if one is installed, if layout was already used, or while a stage executes.
    pub fn install_layout(&self, client: impl StageClient + 'static) -> Status {
        let callbacks = callbacks(client);
        Status::from_raw(unsafe { ffi::margen_stage_install_layout(self.ptr(), &callbacks) })
    }

    /// Installs a paint client (same rules as [`install_layout`](Self::install_layout)).
    pub fn install_paint(&self, client: impl StageClient + 'static) -> Status {
        let callbacks = callbacks(client);
        Status::from_raw(unsafe { ffi::margen_stage_install_paint(self.ptr(), &callbacks) })
    }

    /// Installs a compositing client (same rules as [`install_layout`](Self::install_layout)).
    pub fn install_compositing(&self, client: impl StageClient + 'static) -> Status {
        let callbacks = callbacks(client);
        Status::from_raw(unsafe { ffi::margen_stage_install_compositing(self.ptr(), &callbacks) })
    }

    /// Installs an invalidation client (same rules as [`install_layout`](Self::install_layout)).
    pub fn install_invalidation(&self, client: impl StageClient + 'static) -> Status {
        let callbacks = callbacks(client);
        Status::from_raw(unsafe { ffi::margen_stage_install_invalidation(self.ptr(), &callbacks) })
    }

    /// Installs a control-metrics client (same rules as [`install_layout`](Self::install_layout)).
    pub fn install_control_metrics(&self, client: impl StageClient + 'static) -> Status {
        let callbacks = callbacks(client);
        Status::from_raw(unsafe { ffi::margen_stage_install_control_metrics(self.ptr(), &callbacks) })
    }

    /// Detaches the client of `kind`: tells it and that kind's typed families about every bound renderer, revokes family handles
    /// gated on `kind`, and (for layout) destroys the layout attachments. The tree stays bound and inspectable. [`Status::Busy`]
    /// while a stage executes.
    pub fn detach_service(&self, kind: StageKind) -> Status {
        Status::from_raw(unsafe { ffi::margen_stage_detach_service(self.ptr(), kind as u8) })
    }

    /// Whether `kind` can run now: [`Status::Ok`], the matching `Missing*` status, or [`Status::Detached`]. Asking is not use.
    pub fn require(&self, kind: StageKind) -> Status {
        Status::from_raw(unsafe { ffi::margen_stage_require(self.ptr(), kind as u8) })
    }

    /// True once [`detach_service`](Self::detach_service) really detached an installed client of `kind`.
    pub fn was_detached(&self, kind: StageKind) -> bool {
        unsafe { ffi::margen_stage_was_detached(self.ptr(), kind as u8) }
    }

    /// Runs the layout client on `renderer`, as the render tree does (this marks layout used). [`Status::MissingLayout`] (or
    /// [`Status::Detached`]) when there is no client to run.
    pub fn run_layout(&self, renderer: &Renderer) -> Status {
        Status::from_raw(unsafe { ffi::margen_stage_run_layout(self.ptr(), renderer.raw.as_ptr()) })
    }

    /// Binds `renderer` to these services. [`Status::Busy`] if it is already bound anywhere.
    pub fn attach_renderer(&self, renderer: &Renderer) -> Status {
        Status::from_raw(unsafe { ffi::margen_stage_attach_renderer(self.ptr(), renderer.raw.as_ptr()) })
    }

    /// Unbinds `renderer`: removes its lookup, then tells every installed client and typed family, then destroys its layout
    /// attachment. Does nothing if it is not bound here. Aborts while a stage executes.
    pub fn detach_renderer(&self, renderer: &Renderer) {
        unsafe { ffi::margen_stage_detach_renderer(self.ptr(), renderer.raw.as_ptr()) }
    }

    /// Gives a bound renderer a new layout attachment that records into `probe`. [`Status::InvalidArgument`] if the renderer is
    /// not bound here, [`Status::Busy`] if it already has one or while a stage executes.
    pub fn attach_layout(&self, renderer: &Renderer, probe: &AttachmentProbe) -> Status {
        Status::from_raw(unsafe { ffi::margen_stage_attach_layout(self.ptr(), renderer.raw.as_ptr(), probe.raw.as_ptr()) })
    }

    /// The renderer's layout attachment, read through the native interface.
    pub fn layout_attachment(&self, renderer: &Renderer) -> Option<AttachmentState> {
        let mut published_geometry_version = 0;
        let mut needs_layout = false;
        let found = unsafe {
            ffi::margen_stage_layout_attachment(self.ptr(), renderer.raw.as_ptr(), &mut published_geometry_version, &mut needs_layout)
        };
        found.then_some(AttachmentState { published_geometry_version, needs_layout })
    }

    /// Destroys the renderer's layout attachment, after calling its `willDetach`. Aborts while a stage executes.
    pub fn detach_layout(&self, renderer: &Renderer) {
        unsafe { ffi::margen_stage_detach_layout(self.ptr(), renderer.raw.as_ptr()) }
    }

    /// Ends these services: removes every lookup, detaches every renderer, then drops the clients and family tables. Idempotent.
    pub fn shutdown(&self) {
        unsafe { ffi::margen_stage_shutdown(self.ptr()) }
    }

    /// Installs a fresh counting probe as the test family, optionally gated on a stage capability: a gated family is usable only
    /// while that stage's client is installed. [`Status::Busy`] if the family is already installed.
    pub fn install_probe_family(&self, gate: Option<StageKind>) -> Status {
        let (gated, kind) = optional_kind(gate);
        Status::from_raw(unsafe { ffi::margen_stage_install_probe_family(self.ptr(), gated, kind) })
    }

    /// A cached handle to the test family's slot. It can be taken before the family is installed and starts working when it is.
    pub fn probe_family(&self) -> FamilyHandle {
        let raw = unsafe { ffi::margen_stage_probe_family(self.ptr()) };
        FamilyHandle { raw: NonNull::new(raw).expect("family handle"), _thread: PhantomData }
    }

    /// Installs `probe` as the lifecycle test family, optionally tied to a stage kind. [`Status::Busy`] if one is installed.
    pub fn install_lifecycle_family(&self, probe: &LifecycleProbe, kind: Option<StageKind>) -> Status {
        let (gated, kind) = optional_kind(kind);
        Status::from_raw(unsafe { ffi::margen_stage_install_lifecycle_family(self.ptr(), probe.raw.as_ptr(), gated, kind) })
    }

    /// Begins executing `kind` (`RenderStageExecutionScope`); the execution ends when the returned scope is dropped. Check
    /// [`ExecutionScope::status`]: only one stage executes at a time, and a missing stage cannot start.
    pub fn execute(&self, kind: StageKind) -> ExecutionScope {
        let raw = unsafe { ffi::margen_stage_execution_begin(self.ptr(), kind as u8) };
        ExecutionScope { raw: NonNull::new(raw).expect("execution scope"), _thread: PhantomData }
    }

    /// True while an [`ExecutionScope`] that started successfully is alive.
    pub fn is_executing(&self) -> bool {
        unsafe { ffi::margen_stage_is_executing(self.ptr()) }
    }

    /// A weak reference, which clears when the services are destroyed.
    pub fn downgrade(&self) -> WeakServices {
        let raw = unsafe { ffi::margen_stage_weak_create(self.ptr()) };
        WeakServices { raw: NonNull::new(raw).expect("weak services"), _thread: PhantomData }
    }
}

impl Default for StageServices {
    fn default() -> Self {
        StageServices::new()
    }
}

impl Clone for StageServices {
    fn clone(&self) -> Self {
        // SAFETY: `self` holds a reference, so the services are alive.
        unsafe { StageServices::retain(self.ptr()) }
    }
}

impl Drop for StageServices {
    fn drop(&mut self) {
        // SAFETY: releases the reference this handle owns. The last reference destroys the services, which shuts them down.
        unsafe { ffi::margen_stage_services_release(self.ptr()) }
    }
}

/// A weak reference to [`StageServices`] (`WeakPtr<RenderStageServices>`).
pub struct WeakServices {
    raw: NonNull<ffi::WeakServices>,
    _thread: NotThreadSafe,
}

impl WeakServices {
    pub fn is_alive(&self) -> bool {
        // SAFETY: the weak pointer is owned by `self`.
        unsafe { ffi::margen_stage_weak_is_alive(self.raw.as_ptr()) }
    }
}

impl Drop for WeakServices {
    fn drop(&mut self) {
        // SAFETY: owned by `self`, released once.
        unsafe { ffi::margen_stage_weak_release(self.raw.as_ptr()) }
    }
}

/// A cached handle to the counting test family (`RenderStageFamilyHandle`). It keeps only a weak reference to its services.
pub struct FamilyHandle {
    raw: NonNull<ffi::FamilyHandle>,
    _thread: NotThreadSafe,
}

impl FamilyHandle {
    /// Whether the family can be used now: its services are active, it is installed, and its gating capability (if any) is
    /// present. Like every native use of a handle, this marks a gating capability used.
    pub fn is_usable(&self) -> bool {
        // SAFETY (both methods): the handle is owned by `self`.
        unsafe { ffi::margen_stage_family_handle_is_usable(self.raw.as_ptr()) }
    }

    /// Calls the family's `visit(renderer)` and returns its running count of visits, or `None` when the handle is unusable.
    pub fn visit(&self, renderer: &Renderer) -> Option<u32> {
        let mut count = 0;
        let usable = unsafe { ffi::margen_stage_family_handle_visit(self.raw.as_ptr(), renderer.raw.as_ptr(), &mut count) };
        usable.then_some(count)
    }
}

impl Drop for FamilyHandle {
    fn drop(&mut self) {
        // SAFETY: owned by `self`, released once.
        unsafe { ffi::margen_stage_family_handle_release(self.raw.as_ptr()) }
    }
}

/// A typed family with a lifecycle hook (`RenderStageFamilyLifecycle`) that counts the renderer detaches it hears.
pub struct LifecycleProbe {
    raw: NonNull<ffi::LifecycleProbe>,
    _thread: NotThreadSafe,
}

impl LifecycleProbe {
    pub fn new() -> LifecycleProbe {
        // SAFETY: the shim returns a new probe holding one reference, which this value owns.
        let raw = unsafe { ffi::margen_stage_lifecycle_probe_create() };
        LifecycleProbe { raw: NonNull::new(raw).expect("lifecycle probe"), _thread: PhantomData }
    }

    /// How many `willDetachRenderer` calls the family received.
    pub fn detaches(&self) -> u32 {
        // SAFETY: `self` holds a reference.
        unsafe { ffi::margen_stage_lifecycle_probe_detaches(self.raw.as_ptr()) }
    }
}

impl Default for LifecycleProbe {
    fn default() -> Self {
        LifecycleProbe::new()
    }
}

impl Drop for LifecycleProbe {
    fn drop(&mut self) {
        // SAFETY: releases the reference this value owns; installed families hold their own.
        unsafe { ffi::margen_stage_lifecycle_probe_release(self.raw.as_ptr()) }
    }
}

/// What a layout attachment reports through its interface.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AttachmentState {
    pub published_geometry_version: u64,
    pub needs_layout: bool,
}

/// Something that happened to a probe layout attachment.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AttachmentEvent {
    /// `willDetach` was called. `renderer_bound` says whether the renderer still resolved to its services at that moment (it
    /// does when only layout is detached; it does not when the renderer itself is being detached).
    WillDetach { renderer_bound: bool },
    /// The attachment was destroyed.
    Destroyed,
}

/// Records what happens to the layout attachments made from it ([`StageServices::attach_layout`]). It outlives them, so the record
/// stays readable after the native side destroyed the attachment.
pub struct AttachmentProbe {
    raw: NonNull<ffi::AttachmentProbe>,
    _thread: NotThreadSafe,
}

impl AttachmentProbe {
    /// A probe whose attachments report this geometry version and needs-layout flag.
    pub fn new(published_geometry_version: u64, needs_layout: bool) -> AttachmentProbe {
        // SAFETY: the shim returns a new probe holding one reference, which this value owns.
        let raw = unsafe { ffi::margen_stage_attachment_probe_create(published_geometry_version, needs_layout) };
        AttachmentProbe { raw: NonNull::new(raw).expect("attachment probe"), _thread: PhantomData }
    }

    /// Everything recorded so far, in order.
    pub fn events(&self) -> Vec<AttachmentEvent> {
        // SAFETY: `self` holds a reference; the buffer has room for `capacity` events.
        let total = unsafe { ffi::margen_stage_attachment_probe_events(self.raw.as_ptr(), std::ptr::null_mut(), 0) };
        let mut raw = vec![0u8; total];
        let copied = unsafe { ffi::margen_stage_attachment_probe_events(self.raw.as_ptr(), raw.as_mut_ptr(), raw.len()) };
        assert_eq!(copied, total);
        raw.into_iter()
            .map(|event| match event {
                ffi::EVENT_WILL_DETACH_UNBOUND => AttachmentEvent::WillDetach { renderer_bound: false },
                ffi::EVENT_WILL_DETACH_BOUND => AttachmentEvent::WillDetach { renderer_bound: true },
                ffi::EVENT_DESTROYED => AttachmentEvent::Destroyed,
                other => panic!("unknown attachment event {other}"),
            })
            .collect()
    }

    /// Whether the most recent attachment made from this probe is still alive (its `WeakPtr` has not cleared).
    pub fn is_alive(&self) -> bool {
        // SAFETY: `self` holds a reference.
        unsafe { ffi::margen_stage_attachment_probe_is_alive(self.raw.as_ptr()) }
    }
}

impl Drop for AttachmentProbe {
    fn drop(&mut self) {
        // SAFETY: releases the reference this value owns; live attachments hold their own.
        unsafe { ffi::margen_stage_attachment_probe_release(self.raw.as_ptr()) }
    }
}

/// A running stage (`RenderStageExecutionScope`). Dropping it ends the execution, if it began.
pub struct ExecutionScope {
    raw: NonNull<ffi::Execution>,
    _thread: NotThreadSafe,
}

impl ExecutionScope {
    /// [`Status::Ok`] if the stage began executing; otherwise why not (a missing stage, or [`Status::Busy`] if one is running).
    pub fn status(&self) -> Status {
        // SAFETY: the scope is owned by `self`.
        Status::from_raw(unsafe { ffi::margen_stage_execution_status(self.raw.as_ptr()) })
    }
}

impl Drop for ExecutionScope {
    fn drop(&mut self) {
        // SAFETY: owned by `self`, ended once. The scope holds its own reference to the services.
        unsafe { ffi::margen_stage_execution_end(self.raw.as_ptr()) }
    }
}

/// Binds a document to services for a scope (`RenderTreeStageScope`). When it ends, it removes the document's lookup and shuts
/// the services down.
pub struct TreeScope<'a> {
    raw: NonNull<ffi::TreeScope>,
    _document: PhantomData<&'a Document>,
    _thread: NotThreadSafe,
}

impl<'a> TreeScope<'a> {
    /// `None` if `services` are not active or `document` is already bound.
    pub fn new(document: &'a Document, services: &StageServices) -> Option<TreeScope<'a>> {
        // SAFETY: both are alive; the scope takes its own reference to the services and borrows the document for 'a.
        let raw = unsafe { ffi::margen_stage_tree_scope_begin(document.raw.as_ptr(), services.ptr()) };
        NonNull::new(raw).map(|raw| TreeScope { raw, _document: PhantomData, _thread: PhantomData })
    }
}

impl Drop for TreeScope<'_> {
    fn drop(&mut self) {
        // SAFETY: owned by `self`, ended once, while the borrowed document is still alive.
        unsafe { ffi::margen_stage_tree_scope_end(self.raw.as_ptr()) }
    }
}

/// Binds a renderer to services for a scope (`RenderStageRendererBinding`). When it ends, the renderer is detached (if its services
/// still exist).
pub struct RendererBinding<'a> {
    raw: NonNull<ffi::Binding>,
    _renderer: PhantomData<&'a Renderer>,
    _thread: NotThreadSafe,
}

impl<'a> RendererBinding<'a> {
    /// `None` if `services` are not active or `renderer` is already bound.
    pub fn new(services: &StageServices, renderer: &'a Renderer) -> Option<RendererBinding<'a>> {
        // SAFETY: both are alive; the binding borrows the renderer for 'a and keeps only a weak reference to the services.
        let raw = unsafe { ffi::margen_stage_binding_begin(services.ptr(), renderer.raw.as_ptr()) };
        NonNull::new(raw).map(|raw| RendererBinding { raw, _renderer: PhantomData, _thread: PhantomData })
    }
}

impl Drop for RendererBinding<'_> {
    fn drop(&mut self) {
        // SAFETY: owned by `self`, ended once, while the borrowed renderer is still alive. Aborts if a stage is executing.
        unsafe { ffi::margen_stage_binding_end(self.raw.as_ptr()) }
    }
}

/// Integrated trees: the path the engine itself uses. An installer registered once (by the composition root that links the real
/// stages) fills each new tree's services, and renderers join their document's tree as they are created.
///
/// The native code cannot unregister an installer, so the first [`set_installer`](integrated::set_installer) lasts for the process:
/// after it, [`attach`](integrated::attach) creates integrated trees even while the installer is cleared. Tests that need the
/// unregistered behaviour belong in a separate test binary.
pub mod integrated {
    use super::{ffi, Document, DocumentId, Renderer, StageServices};
    use std::ffi::c_void;

    /// The installer: called with each new tree's services and its document.
    pub type Installer = fn(&StageServices, DocumentId);

    unsafe extern "C" fn forward(context: *mut c_void, services: *mut ffi::Services, document: *mut ffi::Document) {
        // SAFETY: `context` is the `Installer` fn pointer stored by `set_installer`; `services` is alive for this call.
        let installer: Installer = unsafe { std::mem::transmute::<*mut c_void, Installer>(context) };
        let services = unsafe { StageServices::retain(services) };
        installer(&services, DocumentId(document as usize));
    }

    /// Sets the installer run for every new integrated tree, or clears it with `None`.
    pub fn set_installer(installer: Option<Installer>) {
        match installer {
            // SAFETY: a fn pointer round-trips through a data pointer on every supported platform; `forward` turns it back.
            Some(installer) => unsafe { ffi::margen_stage_set_integrated_installer(Some(forward), installer as *mut c_void) },
            None => unsafe { ffi::margen_stage_set_integrated_installer(None, std::ptr::null_mut()) },
        }
    }

    /// New services for `document`, filled by the registered installer (`createIntegratedRenderStageServices`).
    pub fn create(document: &Document) -> StageServices {
        // SAFETY: the shim returns new services holding one reference, which the handle owns.
        let raw = unsafe { ffi::margen_stage_create_integrated(document.raw.as_ptr()) };
        StageServices { raw: std::ptr::NonNull::new(raw).expect("integrated services"), _thread: std::marker::PhantomData }
    }

    /// The render tree's creation hook: binds `renderer` to its document's integrated tree, creating the tree for the first
    /// renderer. Does nothing while no installer was ever registered.
    pub fn attach(document: &Document, renderer: &Renderer) {
        // SAFETY: both tokens are alive.
        unsafe { ffi::margen_stage_attach_integrated(document.raw.as_ptr(), renderer.raw.as_ptr()) }
    }

    /// The render tree's destruction hook: unbinds `renderer`; the last renderer of an integrated tree shuts the tree down.
    /// Dropping a [`Renderer`] does this too.
    pub fn detach(renderer: &Renderer) {
        // SAFETY: the token is alive.
        unsafe { ffi::margen_stage_detach_integrated(renderer.raw.as_ptr()) }
    }
}

// The README's Rust example is compiled and run as a doc test, so it cannot drift from the API.
#[cfg(doctest)]
#[doc = include_str!("../README.md")]
pub struct ReadmeDoctests;
