//! Integrated trees: the path the engine takes when a composition root has registered a stage installer. Every new integrated
//! tree is filled by the installer, and renderers join their document's tree as they are created.
//!
//! This is its own test binary because a registered installer lasts for the whole process (see `rendertree::integrated`).
//! The installer here installs the probe family, as `installProbe` does in `webkit/Source/Margen/g5_plumbing.cpp`.

use rendertree::{integrated, Document, DocumentId, Renderer, StageKind, StageServices, Status};
use std::cell::RefCell;

thread_local! {
    /// What the installer saw on this thread: the document it was called for and the status of its install.
    static INSTALLED: RefCell<Vec<(DocumentId, Status)>> = const { RefCell::new(Vec::new()) };
}

/// Installs the probe family into each new integrated tree and records the result (a failed assertion here would abort, since it
/// runs inside a native call).
fn install_probe(services: &StageServices, document: DocumentId) {
    let status = services.install_probe_family(None);
    INSTALLED.with(|installed| installed.borrow_mut().push((document, status)));
}

fn installed() -> Vec<(DocumentId, Status)> {
    INSTALLED.with(|installed| installed.borrow().clone())
}

/// Registers the installer and forgets earlier records (tests may share a thread when run with `--test-threads=1`).
fn register() {
    INSTALLED.with(|installed| installed.borrow_mut().clear());
    integrated::set_installer(Some(install_probe));
}

#[test]
fn installer_fills_each_new_integrated_tree() {
    register();
    let document = Document::new();
    let services = integrated::create(&document);
    assert_eq!(installed(), vec![(document.id(), Status::Ok)]);
    // The installer already filled the family slot.
    assert_eq!(services.install_probe_family(None), Status::Busy);
    let cached = services.probe_family();
    assert_eq!(cached.visit(&Renderer::new()), Some(1));
    // Only what the installer installed is present.
    assert_eq!(services.require(StageKind::Layout), Status::MissingLayout);
    assert_eq!(services.require(StageKind::Compositing), Status::MissingCompositing);
    // Creating the services binds nothing.
    assert_eq!(document.bound_services(), None);
}

#[test]
fn renderers_share_their_documents_integrated_tree() {
    register();
    let document = Document::new();
    let first = Renderer::new();
    let second = Renderer::new();

    // The first renderer creates the document's tree; the second joins it.
    integrated::attach(&document, &first);
    let tree = document.bound_services().expect("the first renderer creates the tree");
    assert_eq!(first.bound_services(), Some(tree));
    integrated::attach(&document, &second);
    assert_eq!(second.bound_services(), Some(tree));
    assert_eq!(installed(), vec![(document.id(), Status::Ok)]); // One tree, filled once.

    // The tree lives until its last renderer leaves.
    integrated::detach(&first);
    assert_eq!(first.bound_services(), None);
    assert_eq!(document.bound_services(), Some(tree));
    drop(second); // Dropping a renderer leaves its tree, as a destroyed renderer does.
    assert_eq!(document.bound_services(), None);

    // The next renderer starts a new tree.
    let third = Renderer::new();
    integrated::attach(&document, &third);
    assert!(third.bound_services().is_some());
    assert_eq!(installed().len(), 2);
    integrated::detach(&third);
    assert_eq!(document.bound_services(), None);
}
