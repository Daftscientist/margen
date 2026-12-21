//! Handles and reference counting: every returned handle is a new reference, Clone retains, Drop releases, and
//! all handles of one object share one address.
mod common;
use common::*;
use std::collections::HashSet;

#[test]
fn new_handle_owns_the_only_reference() {
    on_document_thread(|| {
        let before = live_objects();
        let object = new_object("a").unwrap();
        assert_eq!(ref_count(&object), 1);
        assert_eq!(live_objects(), before + 1);
        drop(object);
        assert_eq!(live_objects(), before);
    });
}

#[test]
fn clone_retains_and_drop_releases() {
    on_document_thread(|| {
        let before = live_objects();
        let object = new_object("a").unwrap();
        let second = object.clone();
        assert_eq!(ref_count(&object), 2);
        assert_eq!(object, second, "clones are the same object");
        drop(object);
        assert_eq!(ref_count(&second), 1);
        assert_eq!(live_objects(), before + 1, "the object lives while any reference does");
        drop(second);
        assert_eq!(live_objects(), before);
    });
}

#[test]
fn getter_results_are_new_references_to_the_same_object() {
    on_document_thread(|| {
        let object = new_object("a").unwrap();
        let same = same_object(&object);
        assert_eq!(same, object);
        assert_eq!(ref_count(&object), 2);
        drop(same);
        assert_eq!(ref_count(&object), 1);
    });
}

#[test]
fn borrowed_and_raw_handles() {
    on_document_thread(|| {
        let object = new_object("a").unwrap();
        // Adopting a borrowed pointer adds a reference.
        let borrowed = unsafe { TestObject::from_borrowed(object.as_ptr()) }.unwrap();
        assert_eq!(ref_count(&object), 2);
        // into_raw gives the reference away without releasing; from_owned takes it back.
        let raw = borrowed.into_raw();
        assert_eq!(ref_count(&object), 2);
        let back = unsafe { TestObject::from_owned(raw) }.unwrap();
        drop(back);
        assert_eq!(ref_count(&object), 1);
        // Null pointers are None, not handles.
        assert!(unsafe { TestObject::from_owned(std::ptr::null_mut()) }.is_none());
        assert!(unsafe { TestObject::from_borrowed(std::ptr::null_mut()) }.is_none());
    });
}

#[test]
fn handles_point_at_the_root_part() {
    on_document_thread(|| {
        let object = new_object("a").unwrap();
        // The C++ object has its TestRoot part at an offset; the handle is that part's address.
        assert!(unsafe { margen_test_object_handle_is_root_address(object.as_ptr()) });
        // So the upcast is free, the same address, and does not add a reference.
        let root = as_root(&object);
        assert_eq!(root.as_ptr().cast::<()>(), object.as_ptr().cast::<()>());
        assert_eq!(ref_count(&object), 2, "one for `object`, one for the clone that became `root`");
        // The checked downcast finds the object again, and refuses a root that is not a TestObject.
        assert_eq!(downcast(&root).as_ref(), Some(&object));
        assert!(downcast(&new_root()).is_none());
        // Releasing through the ancestor's release function works.
        drop(root);
        assert_eq!(ref_count(&object), 1);
    });
}

#[test]
fn identity_equality_and_hashing() {
    on_document_thread(|| {
        let a = new_object("a").unwrap();
        let b = new_object("a").unwrap();
        assert_ne!(a, b, "equal names, different objects");
        let set: HashSet<TestObject> = [a.clone(), a.clone(), b.clone()].into_iter().collect();
        assert_eq!(set.len(), 2);
        assert!(format!("{a:?}").starts_with("TestObject(0x"));
    });
}

#[test]
fn many_handles_balance() {
    on_document_thread(|| {
        let before = live_objects();
        let objects: Vec<TestObject> = (0..100).map(|i| new_object(&format!("n{i}")).unwrap()).collect();
        let copies: Vec<TestObject> = objects.iter().flat_map(|o| [o.clone(), same_object(o)]).collect();
        assert_eq!(live_objects(), before + 100);
        assert!(objects.iter().all(|o| ref_count(o) == 3));
        drop(objects);
        assert_eq!(live_objects(), before + 100);
        drop(copies);
        assert_eq!(live_objects(), before);
    });
}
