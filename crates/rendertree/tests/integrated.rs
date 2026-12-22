//! Integrated trees: the path the engine takes when a composition root has registered a stage installer. Every new integrated
//! tree is filled by the installer, and renderers join their document's tree as they are created.
//!
//! This is its own test binary because a registered installer lasts for the whole process (see `rendertree::stage::integrated`).
//! The installer here installs the probe family, as `installProbe` does in `native/Source/Margen/g5_plumbing.cpp`.

use rendertree::stage::{integrated, Document, DocumentId, Renderer, StageKind, StageServices, Status};
use std::sync::Mutex;

/// What the installer saw: the document each new tree was made for and the status of its install. The installer runs on
/// the engine thread, for every test of this binary, and the tests run in parallel, so each test reads only the records
/// of its own documents.
static INSTALLED: Mutex<Vec<(DocumentId, Status)>> = Mutex::new(Vec::new());

/// Installs the probe family into each new integrated tree and records the result (a failed assertion here would abort, since it
/// runs inside a native call).
fn install_probe(services: &StageServices, document: DocumentId) {
    let status = services.install_probe_family(None);
    INSTALLED.lock().unwrap().push((document, status));
}

/// The installer's records for `document`.
fn installed(document: &Document) -> Vec<(DocumentId, Status)> {
    INSTALLED.lock().unwrap().iter().filter(|(id, _)| *id == document.id()).copied().collect()
}

/// Registers the installer and forgets earlier records for `document`'s address (a document of an earlier test may have
/// had it).
fn register(document: &Document) {
    INSTALLED.lock().unwrap().retain(|(id, _)| *id != document.id());
    integrated::set_installer(Some(install_probe));
}

#[test]
fn installer_fills_each_new_integrated_tree() {
    let document = Document::new();
    register(&document);
    let services = integrated::create(&document);
    assert_eq!(installed(&document), vec![(document.id(), Status::Ok)]);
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
    let document = Document::new();
    register(&document);
    let first = Renderer::new();
    let second = Renderer::new();

    // The first renderer creates the document's tree; the second joins it.
    integrated::attach(&document, &first);
    let tree = document.bound_services().expect("the first renderer creates the tree");
    assert_eq!(first.bound_services(), Some(tree));
    integrated::attach(&document, &second);
    assert_eq!(second.bound_services(), Some(tree));
    assert_eq!(installed(&document), vec![(document.id(), Status::Ok)]); // One tree, filled once.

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
    assert_eq!(installed(&document).len(), 2);
    integrated::detach(&third);
    assert_eq!(document.bound_services(), None);
}
