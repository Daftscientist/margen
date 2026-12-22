//! Rust semantics: the language's own rules applied to the library's types. The shared suite (`conformance.rs`) checks that
//! Rust behaves like every other language; this checks what only Rust has: ownership and `Drop` (a handle releases its
//! reference exactly once, in any drop order), `Clone` sharing one object, lifetimes (a `Document` keeps working after
//! its `Window` is gone, with no borrow tying them), `Send` and `Sync` as the type system sees them, closures that own what
//! they capture and drop it exactly once, errors that work with `?`, `Box<dyn Error>` and `std::error::Error`, and
//! `Arc<Mutex<_>>` shared with listeners.
//!
//! The tests share one engine and one process, so they take turns where they read the process-wide counters.

use margen::dom::{Document, Element, Event, EventListener};
use margen::{DomException, Window, WindowInit};
use std::error::Error;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex, MutexGuard, Once, Weak};

static TURN: Mutex<()> = Mutex::new(());
static COUNTING: Once = Once::new();

fn turn() -> MutexGuard<'static, ()> {
    let guard = TURN.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    COUNTING.call_once(margen_abi::testing::enable);
    guard
}

fn live() -> i32 {
    margen_abi::testing::live_objects()
}

#[test]
fn a_handle_releases_its_reference_once_when_it_goes_out_of_scope() {
    let _turn = turn();
    let before = live();
    {
        let document = Window::new(WindowInit::default()).unwrap().document();
        {
            let _element = document.create_element("div", None).unwrap();
            assert_eq!(live(), before + 2);
        }
        assert_eq!(live(), before + 1, "an element nothing holds is freed");
    }
    assert_eq!(live(), before);
}

#[test]
fn a_clone_shares_the_object_and_the_last_drop_frees_it() {
    let _turn = turn();
    let before = live();
    let document = Window::new(WindowInit::default()).unwrap().document();
    let element = document.create_element("p", None).unwrap();
    let copy = element.clone();
    assert_eq!(live(), before + 2, "one object, two references");
    assert!(element == copy, "equal means the same object");
    drop(element);
    assert_eq!(copy.tag_name(), "P", "the copy still holds it");
    drop(copy);
    assert_eq!(live(), before + 1);
    drop(document);
    assert_eq!(live(), before);
}

#[test]
fn drop_order_does_not_matter() {
    let _turn = turn();
    let before = live();
    // Window first, document second, element last: every order frees everything once.
    let window = Window::new(WindowInit::default()).unwrap();
    let document = window.document();
    let element = document.create_element("section", None).unwrap();
    document.append_child(&element).unwrap();
    drop(window);
    drop(document);
    assert_eq!(element.tag_name(), "SECTION", "the element outlives the document and the window");
    drop(element);
    assert_eq!(live(), before);

    // And the reverse.
    let window = Window::new(WindowInit::default()).unwrap();
    let document = window.document();
    let element = document.create_element("section", None).unwrap();
    drop(element);
    drop(document);
    drop(window);
    assert_eq!(live(), before);
}

#[test]
fn a_document_has_no_lifetime_tied_to_its_window() {
    // This compiles only because `document()` returns an owned handle: nothing borrows the window.
    fn document_of_a_window_that_is_gone() -> Document {
        let window = Window::new(WindowInit::default()).unwrap();
        window.document()
    }
    let _turn = turn();
    let document = document_of_a_window_that_is_gone();
    assert_eq!(document.create_element("i", None).unwrap().tag_name(), "I");
}

#[test]
fn a_closure_is_dropped_exactly_once_with_the_listener() {
    let _turn = turn();
    static DROPS: AtomicUsize = AtomicUsize::new(0);
    struct Witness(Arc<AtomicUsize>);
    impl Drop for Witness {
        fn drop(&mut self) {
            self.0.fetch_add(1, Ordering::SeqCst);
            DROPS.fetch_add(1, Ordering::SeqCst);
        }
    }
    let drops = Arc::new(AtomicUsize::new(0));
    {
        let document = Window::new(WindowInit::default()).unwrap().document();
        let target = document.create_element("div", None).unwrap();
        let witness = Witness(drops.clone());
        let listener = EventListener::new(move |_event| {
            let _ = &witness; // the closure owns the witness
        });
        target.add_event_listener("ping", Some(&listener), None).unwrap();
        drop(listener);
        assert_eq!(drops.load(Ordering::SeqCst), 0, "the element's list still holds the listener, so the closure lives");
        target.dispatch_event(&Event::new("ping", None).unwrap()).unwrap();
        assert_eq!(drops.load(Ordering::SeqCst), 0);
    }
    assert_eq!(drops.load(Ordering::SeqCst), 1, "the closure's captures are dropped once, when the last holder is gone");
}

#[test]
fn a_listener_that_holds_its_target_weakly_does_not_make_a_cycle() {
    let _turn = turn();
    let before = live();
    {
        let document = Window::new(WindowInit::default()).unwrap().document();
        let target = Arc::new(Mutex::new(Some(document.create_element("div", None).unwrap())));
        let weak: Weak<Mutex<Option<Element>>> = Arc::downgrade(&target);
        let seen = Arc::new(AtomicUsize::new(0));
        let counter = seen.clone();
        let listener = EventListener::new(move |_event| {
            if let Some(strong) = weak.upgrade() {
                if strong.lock().unwrap().as_ref().is_some() {
                    counter.fetch_add(1, Ordering::SeqCst);
                }
            }
        });
        let element = target.lock().unwrap().clone().unwrap();
        element.add_event_listener("ping", Some(&listener), None).unwrap();
        element.dispatch_event(&Event::new("ping", None).unwrap()).unwrap();
        assert_eq!(seen.load(Ordering::SeqCst), 1);
        drop(element);
        drop(target); // the last strong reference: the listener's weak one cannot keep the element
    }
    assert_eq!(live(), before, "no cycle: everything was released");
}

#[test]
fn errors_work_with_the_question_mark_and_box_dyn_error() {
    fn build() -> Result<String, Box<dyn Error + Send + Sync>> {
        let document = Window::new(WindowInit::default())?.document();
        let element = document.create_element("two words", None)?; // fails: not a valid name
        Ok(element.tag_name())
    }
    let _turn = turn();
    let error = build().unwrap_err();
    assert!(error.to_string().contains("InvalidCharacterError"), "{error}");
    let dom = error.downcast_ref::<DomException>().expect("the error is a DomException");
    assert_eq!(dom.name, "InvalidCharacterError");
    fn is_error<E: Error + Send + Sync + 'static>() {}
    is_error::<DomException>();
}

#[test]
fn a_failed_call_changes_nothing_and_leaks_nothing() {
    let _turn = turn();
    let before = live();
    let strings = margen_abi::testing::live_strings();
    {
        let document = Window::new(WindowInit::default()).unwrap().document();
        assert!(document.create_element("two words", None).is_err());
        assert_eq!(document.create_element("ok", None).unwrap().tag_name(), "OK");
    }
    assert_eq!(live(), before);
    assert_eq!(margen_abi::testing::live_strings(), strings);
}

#[test]
fn handles_move_between_threads_and_into_closures() {
    let _turn = turn();
    let before = live();
    let document = Window::new(WindowInit::default()).unwrap().document();
    let element = document.create_element("div", None).unwrap();
    let id = std::thread::spawn(move || {
        element.set_id("moved").unwrap();
        element.id() // `element` was moved in and is dropped here, on this thread
    })
    .join()
    .unwrap();
    assert_eq!(id, "moved");
    drop(document);
    assert_eq!(live(), before);
}

#[test]
fn scoped_threads_may_borrow_a_handle() {
    // Borrowing across threads needs `Sync`: no clone, no `Arc`, the borrow checker sees that the threads end first.
    let _turn = turn();
    let before = live();
    {
        let document = Window::new(WindowInit::default()).unwrap().document();
        let element = document.create_element("div", None).unwrap();
        std::thread::scope(|scope| {
            for n in 0..4 {
                let element = &element;
                scope.spawn(move || element.set_attribute(&format!("data-{n}"), "set").unwrap());
            }
        });
        assert!((0..4).all(|n| element.has_attribute(&format!("data-{n}")).unwrap()));
    }
    assert_eq!(live(), before);
}

#[test]
fn shared_state_with_a_listener_is_ordinary_arc_and_mutex() {
    let _turn = turn();
    let document = Window::new(WindowInit::default()).unwrap().document();
    let target = document.create_element("div", None).unwrap();
    let heard = Arc::new(Mutex::new(Vec::<String>::new()));
    let sink = heard.clone();
    let listener = EventListener::new(move |event| sink.lock().unwrap().push(event.type_()));
    target.add_event_listener("a", Some(&listener), None).unwrap();
    target.add_event_listener("b", Some(&listener), None).unwrap();
    for name in ["a", "b", "a"] {
        target.dispatch_event(&Event::new(name, None).unwrap()).unwrap();
    }
    assert_eq!(*heard.lock().unwrap(), ["a", "b", "a"]);
}
