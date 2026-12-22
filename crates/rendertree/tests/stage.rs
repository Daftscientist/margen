//! The render stage contract on its own: the real `RenderStageServices` (compiled from the vendored engine source) driven
//! through the shim, with no document, renderer, layout engine or painter behind it.
//!
//! These are the document-free checks of `native/Source/Margen/g5_plumbing.cpp` `main()` (lines 826-900), one test per group.
//! The engine test runs them against a live page; here the page's renderer and its detached `Document` are opaque identities, and
//! the "integrated" context (filled by the engine's stage registrar) is a context whose clients are installed explicitly. Checks
//! that need the engine itself (automatic contexts on a loaded page, `RenderTreeBuilder`, navigation teardown, the real layout and
//! paint stages) stay in `g5_plumbing.cpp`.
//!
//! Integrated trees with a registered installer are tested in `tests/integrated.rs`: registering an installer lasts for the
//! whole process, and the last test here needs a process where none was ever registered.

use rendertree::stage::{
    integrated, AttachmentEvent, AttachmentProbe, AttachmentState, CountingClient, Document, LifecycleProbe, Renderer, RendererBinding,
    StageKind, StageServices, Status, TreeScope,
};

/// A context with a counting layout client and the probe family gated on layout: the "late" context of g5_plumbing.cpp after
/// its late layout capability arrived.
fn with_layout() -> (StageServices, CountingClient) {
    let services = StageServices::new();
    assert_eq!(services.install_probe_family(Some(StageKind::Layout)), Status::Ok);
    let layout = CountingClient::default();
    assert_eq!(services.install_layout(layout.clone()), Status::Ok);
    (services, layout)
}

#[test]
fn bare_services_report_every_stage_missing() {
    let bare = StageServices::new();
    assert_eq!(bare.require(StageKind::Layout), Status::MissingLayout);
    assert_eq!(bare.require(StageKind::Paint), Status::MissingPaint);
    assert_eq!(bare.require(StageKind::Compositing), Status::MissingCompositing);
    assert_eq!(bare.require(StageKind::Invalidation), Status::MissingInvalidation);
    assert_eq!(bare.require(StageKind::ControlMetrics), Status::MissingControlMetrics);
    assert!(!bare.probe_family().is_usable());
}

#[test]
fn reinstall_is_busy_once_a_slot_is_filled_or_used() {
    let renderer = Renderer::new();

    // A filled family slot refuses a second family (the integrated context already has the probe family from its installer).
    let integrated = StageServices::new();
    assert_eq!(integrated.install_probe_family(None), Status::Ok);
    assert_eq!(integrated.install_probe_family(None), Status::Busy);
    let cached = integrated.probe_family();
    assert!(cached.is_usable());
    // Each context has its own family table.
    let bare = StageServices::new();
    assert_eq!(bare.install_probe_family(None), Status::Ok);
    let other = bare.probe_family();
    assert!(other.is_usable());
    assert_eq!(cached.visit(&renderer), Some(1));
    assert_eq!(cached.visit(&renderer), Some(2));
    assert_eq!(other.visit(&renderer), Some(1));

    // A service that was used cannot be replaced after it is detached.
    let (late, layout) = with_layout();
    let binding = RendererBinding::new(&late, &renderer).expect("renderer binds");
    {
        let execution = late.execute(StageKind::Layout);
        assert_eq!(execution.status(), Status::Ok);
        assert_eq!(late.run_layout(&renderer), Status::Ok);
    }
    assert_eq!(layout.layouts.get(), 1);
    // First use of layout does not seal a different capability.
    assert_eq!(late.install_paint(CountingClient::default()), Status::Ok);
    assert_eq!(late.detach_service(StageKind::Layout), Status::Ok);
    assert_eq!(late.install_layout(CountingClient::default()), Status::Busy);
    assert_eq!(late.install_probe_family(Some(StageKind::Layout)), Status::Busy);
    drop(binding);

    // A service that was never used can be detached and installed again.
    let unused = StageServices::new();
    assert_eq!(unused.install_layout(CountingClient::default()), Status::Ok);
    assert_eq!(unused.require(StageKind::Layout), Status::Ok); // Inspection is not use.
    assert_eq!(unused.detach_service(StageKind::Layout), Status::Ok);
    assert_eq!(unused.install_layout(CountingClient::default()), Status::Ok);
}

#[test]
fn late_capability_fills_a_cached_family_slot() {
    let renderer = Renderer::new();
    let late = StageServices::new();
    let handle = late.probe_family();
    assert!(!handle.is_usable());
    let _binding = RendererBinding::new(&late, &renderer).expect("renderer binds");
    assert_eq!(renderer.bound_services(), Some(late.id()));
    assert_eq!(late.require(StageKind::Layout), Status::MissingLayout);
    assert_eq!(late.install_probe_family(Some(StageKind::Layout)), Status::Ok);
    assert!(!handle.is_usable()); // An installed table alone is not a layout capability.
    assert_eq!(late.install_layout(CountingClient::default()), Status::Ok);
    assert!(handle.is_usable());
    assert_eq!(handle.visit(&renderer), Some(1)); // The formerly empty cached slot now works.
}

#[test]
fn detaching_a_capability_revokes_its_family_handles() {
    let renderer = Renderer::new();
    let (late, layout) = with_layout();
    let handle = late.probe_family();
    let _binding = RendererBinding::new(&late, &renderer).expect("renderer binds");
    assert_eq!(handle.visit(&renderer), Some(1));
    {
        let execution = late.execute(StageKind::Layout);
        assert_eq!(execution.status(), Status::Ok);
        assert_eq!(late.run_layout(&renderer), Status::Ok);
    }
    assert_eq!(late.install_paint(CountingClient::default()), Status::Ok);
    assert!(!late.was_detached(StageKind::Layout));
    assert_eq!(late.detach_service(StageKind::Layout), Status::Ok);
    assert!(!handle.is_usable());
    assert_eq!(handle.visit(&renderer), None);
    assert!(late.was_detached(StageKind::Layout));
    assert_eq!(layout.detaches.get(), 1); // The detached client heard about the one bound renderer.
    assert_eq!(late.require(StageKind::Layout), Status::MissingLayout);
    assert_eq!(late.require(StageKind::Paint), Status::Ok); // Other capabilities are untouched.
    assert_eq!(renderer.bound_services(), Some(late.id())); // The tree remains inspectable.
}

#[test]
fn detach_service_is_busy_while_a_stage_executes() {
    let renderer = Renderer::new();
    let (late, layout) = with_layout();
    let _binding = RendererBinding::new(&late, &renderer).expect("renderer binds");
    {
        let execution = late.execute(StageKind::Layout);
        assert_eq!(execution.status(), Status::Ok);
        assert_eq!(late.run_layout(&renderer), Status::Ok);
        assert_eq!(late.detach_service(StageKind::Layout), Status::Busy);
    }
    assert_eq!(layout.layouts.get(), 1);
    assert_eq!(late.require(StageKind::Layout), Status::Ok); // The refused detach left the client in place.
    assert_eq!(late.detach_service(StageKind::Layout), Status::Ok);
}

#[test]
fn nested_execution_is_busy() {
    let renderer = Renderer::new();
    let (services, layout) = with_layout();
    let _binding = RendererBinding::new(&services, &renderer).expect("renderer binds");
    {
        let execution = services.execute(StageKind::Layout);
        assert_eq!(execution.status(), Status::Ok);
        let nested = services.execute(StageKind::Layout);
        assert_eq!(nested.status(), Status::Busy);
        drop(nested);
        assert!(services.is_executing()); // Ending the refused scope does not end the running one.
        assert_eq!(services.run_layout(&renderer), Status::Ok);
    }
    assert!(!services.is_executing());
    assert_eq!(layout.layouts.get(), 1);
}

#[test]
fn layout_attachment_hears_will_detach_exactly_once() {
    use AttachmentEvent::{Destroyed, WillDetach};

    // Detaching the layout service: the renderer is still bound when its attachment is told.
    let renderer = Renderer::new();
    let (late, _layout) = with_layout();
    let _binding = RendererBinding::new(&late, &renderer).expect("renderer binds");
    let probe = AttachmentProbe::new(7, false);
    assert_eq!(late.attach_layout(&renderer, &probe), Status::Ok);
    assert!(probe.is_alive());
    assert_eq!(late.detach_service(StageKind::Layout), Status::Ok);
    assert!(!probe.is_alive());
    assert_eq!(probe.events(), vec![WillDetach { renderer_bound: true }, Destroyed]);

    // Ending the tree's scopes: the renderer's lookup is removed before its attachment is told.
    let document = Document::new();
    let renderer = Renderer::new();
    let (services, _layout) = with_layout();
    let probe = AttachmentProbe::new(7, false);
    {
        let _tree = TreeScope::new(&document, &services).expect("document binds");
        let _binding = RendererBinding::new(&services, &renderer).expect("renderer binds");
        assert_eq!(services.attach_layout(&renderer, &probe), Status::Ok);
        assert_eq!(services.layout_attachment(&renderer), Some(AttachmentState { published_geometry_version: 7, needs_layout: false }));
        assert_eq!(probe.events(), vec![]);
    }
    assert!(!probe.is_alive());
    assert_eq!(probe.events(), vec![WillDetach { renderer_bound: false }, Destroyed]);

    // Detaching the attachment directly, then the renderer: the attachment is told once, not again.
    let renderer = Renderer::new();
    let (services, _layout) = with_layout();
    // A refused attachment is dropped without ever being told willDetach.
    let unbound = AttachmentProbe::new(3, true);
    assert_eq!(services.attach_layout(&renderer, &unbound), Status::InvalidArgument); // Not bound to this tree.
    assert_eq!(unbound.events(), vec![Destroyed]);
    assert_eq!(services.attach_renderer(&renderer), Status::Ok);
    let probe = AttachmentProbe::new(3, true);
    assert_eq!(services.attach_layout(&renderer, &probe), Status::Ok);
    let second = AttachmentProbe::new(4, false);
    assert_eq!(services.attach_layout(&renderer, &second), Status::Busy); // One attachment per renderer.
    assert_eq!(second.events(), vec![Destroyed]);
    assert_eq!(services.layout_attachment(&renderer), Some(AttachmentState { published_geometry_version: 3, needs_layout: true }));
    services.detach_layout(&renderer);
    assert_eq!(services.layout_attachment(&renderer), None);
    services.detach_renderer(&renderer);
    assert_eq!(probe.events(), vec![WillDetach { renderer_bound: true }, Destroyed]);
}

#[test]
fn shutdown_is_idempotent() {
    let document = Document::new();
    let renderer = Renderer::new();
    let (services, _layout) = with_layout();
    let cached = services.probe_family();
    let bare = StageServices::new();
    assert_eq!(bare.install_probe_family(None), Status::Ok);
    let other = bare.probe_family();
    let probe = AttachmentProbe::new(7, false);
    {
        let _tree = TreeScope::new(&document, &services).expect("document binds");
        let _binding = RendererBinding::new(&services, &renderer).expect("renderer binds");
        assert_eq!(services.attach_layout(&renderer, &probe), Status::Ok);
    }
    // Ending the tree scope shut the services down.
    assert!(!services.is_active());
    assert!(!cached.is_usable()); // A cached family of the torn-down tree is unusable,
    assert!(other.is_usable()); // while another tree's is not affected.
    assert_eq!(services.require(StageKind::Layout), Status::Detached);
    assert_eq!(probe.events().len(), 2);
    services.shutdown();
    assert_eq!(probe.events().len(), 2);
    assert_eq!(services.require(StageKind::Layout), Status::Detached);
    // Nothing can be installed or bound into a shut-down tree.
    assert_eq!(services.install_paint(CountingClient::default()), Status::Detached);
    assert_eq!(services.attach_renderer(&renderer), Status::Detached);
}

#[test]
fn scopes_and_bindings_remove_their_lookups() {
    let document = Document::new();
    let renderer = Renderer::new();
    let (services, _layout) = with_layout();
    {
        let _tree = TreeScope::new(&document, &services).expect("document binds");
        assert_eq!(document.bound_services(), Some(services.id()));
        assert!(TreeScope::new(&document, &StageServices::new()).is_none()); // A document binds to one tree at a time.
        let _binding = RendererBinding::new(&services, &renderer).expect("renderer binds");
        assert_eq!(renderer.bound_services(), Some(services.id()));
        assert!(RendererBinding::new(&StageServices::new(), &renderer).is_none()); // So does a renderer.
        assert_eq!(services.install_probe_family(None), Status::Busy);
    }
    assert_eq!(document.bound_services(), None);
    assert_eq!(renderer.bound_services(), None);

    // The same identities bind again once every old lookup is gone.
    let bare = StageServices::new();
    assert_eq!(bare.install_probe_family(None), Status::Ok);
    let other = bare.probe_family();
    {
        let _tree = TreeScope::new(&document, &bare).expect("document binds again");
        let _binding = RendererBinding::new(&bare, &renderer).expect("renderer binds again");
        assert_eq!(document.bound_services(), Some(bare.id()));
        assert_eq!(renderer.bound_services(), Some(bare.id()));
    }
    assert!(!other.is_usable()); // That scope shut `bare` down in turn.
    assert_eq!(document.bound_services(), None);
    assert_eq!(renderer.bound_services(), None);
}

#[test]
fn lifecycle_family_hears_detach_when_its_base_kind_was_never_installed() {
    let renderer = Renderer::new();
    let services = StageServices::new();
    let lifecycle = LifecycleProbe::new();
    assert_eq!(services.install_lifecycle_family(&lifecycle, Some(StageKind::Layout)), Status::Ok);
    assert_eq!(services.require(StageKind::Layout), Status::MissingLayout);
    {
        let _binding = RendererBinding::new(&services, &renderer).expect("renderer binds");
        assert_eq!(lifecycle.detaches(), 0);
    }
    assert_eq!(lifecycle.detaches(), 1);
}

#[test]
fn weak_services_clear_when_the_last_handle_drops() {
    let weak;
    {
        let context = StageServices::new();
        weak = context.downgrade();
        assert!(weak.is_alive());
        let copy = context.clone();
        drop(context);
        assert!(weak.is_alive()); // A clone is another reference to the same services.
        drop(copy);
    }
    assert!(!weak.is_alive());
}

#[test]
fn integrated_attach_does_nothing_without_an_installer() {
    let document = Document::new();
    let renderer = Renderer::new();
    integrated::attach(&document, &renderer);
    assert_eq!(renderer.bound_services(), None);
    assert_eq!(document.bound_services(), None);
    integrated::detach(&renderer);
    assert_eq!(renderer.bound_services(), None);
}
