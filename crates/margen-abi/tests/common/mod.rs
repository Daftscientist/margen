//! Shared by the tests: the document thread, and Rust bindings for the test interface of `tests/fixture/fixture.h`
//! written the way generated bindings will be (a [`Handle`] per interface, [`check`] for statuses, closures as
//! callbacks).
#![allow(dead_code, non_camel_case_types)]

use std::any::Any;
use std::ffi::c_void;
use std::panic::{catch_unwind, resume_unwind, AssertUnwindSafe};
use std::sync::mpsc::{channel, Sender};
use std::sync::{Mutex, OnceLock};

use margen_abi::sys::{margen_free_fn, margen_status, margen_string_array};
use margen_abi::{callback, check, DomException, Handle, Interface, OwnedString, Str, StrSlice, StringArray};

// ---- The document thread -------------------------------------------------------------------------------------

type Job = Box<dyn FnOnce() + Send>;

/// Run `f` on the document thread and return its result; a panic in `f` fails the calling test.
///
/// Rust runs each test on its own thread, but the engine belongs to one thread. Like a real multi-threaded
/// program, the tests send their work to that thread.
pub fn on_document_thread<R: Send + 'static>(f: impl FnOnce() -> R + Send + 'static) -> R {
    static JOBS: OnceLock<Mutex<Sender<Job>>> = OnceLock::new();
    let jobs = JOBS.get_or_init(|| {
        let (send, receive) = channel::<Job>();
        std::thread::Builder::new()
            .name("document".into())
            .spawn(move || {
                assert!(margen_abi::init_document_thread(), "this thread must become the document thread");
                for job in receive {
                    job();
                }
            })
            .expect("spawn the document thread");
        Mutex::new(send)
    });
    let (send_result, receive_result) = channel::<Result<R, Box<dyn Any + Send>>>();
    let job: Job = Box::new(move || {
        let _ = send_result.send(catch_unwind(AssertUnwindSafe(f)));
    });
    jobs.lock().unwrap().send(job).expect("the document thread is running");
    match receive_result.recv().expect("the job finished") {
        Ok(value) => value,
        Err(panic) => resume_unwind(panic),
    }
}

// ---- Raw declarations of fixture.h ---------------------------------------------------------------------------

pub enum margen_test_root {}
pub enum margen_test_object {}

pub type margen_test_callback_fn = unsafe extern "C" fn(user_data: *mut c_void, object: *mut margen_test_object, value: i32);

#[repr(C)]
pub struct margen_test_callback {
    pub invoke: margen_test_callback_fn,
    pub user_data: *mut c_void,
    pub free_user_data: margen_free_fn,
}

// Linked whole so that the C tests' references to it resolve whatever the link order.
#[link(name = "margen_abi_test_fixture", kind = "static", modifiers = "+whole-archive")]
extern "C" {
    pub fn margen_test_root_retain(root: *mut margen_test_root) -> *mut margen_test_root;
    pub fn margen_test_root_release(root: *mut margen_test_root);
    pub fn margen_test_root_release_later(root: *mut margen_test_root);
    pub fn margen_test_object_retain(object: *mut margen_test_object) -> *mut margen_test_object;
    pub fn margen_test_object_release(object: *mut margen_test_object);
    pub fn margen_test_object_release_later(object: *mut margen_test_object);
    pub fn margen_test_object_downcast(root: *mut margen_test_root) -> *mut margen_test_object;
    pub fn margen_test_root_new() -> *mut margen_test_root;
    pub fn margen_test_object_new(name: Str<'_>, result: *mut *mut margen_test_object) -> margen_status;
    pub fn margen_test_object_name(object: *mut margen_test_object) -> OwnedString;
    pub fn margen_test_object_set_name(object: *mut margen_test_object, name: Str<'_>) -> margen_status;
    pub fn margen_test_object_nickname(object: *mut margen_test_object) -> OwnedString;
    pub fn margen_test_object_set_nickname(object: *mut margen_test_object, nickname: Str<'_>) -> margen_status;
    pub fn margen_test_object_name_parts(object: *mut margen_test_object, result: *mut margen_string_array) -> margen_status;
    pub fn margen_test_join(parts: StrSlice<'_>) -> OwnedString;
    pub fn margen_test_object_self(object: *mut margen_test_object) -> *mut margen_test_object;
    pub fn margen_test_object_set_callback(object: *mut margen_test_object, callback: margen_test_callback);
    pub fn margen_test_object_clear_callback(object: *mut margen_test_object);
    pub fn margen_test_object_fire(object: *mut margen_test_object, value: i32) -> margen_status;
    pub fn margen_test_root_ref_count(root: *mut margen_test_root) -> u32;
    pub fn margen_test_live_objects() -> usize;
    pub fn margen_test_object_handle_is_root_address(object: *mut margen_test_object) -> bool;
}

// ---- Safe wrappers, as the generator would write them ---------------------------------------------------------

pub struct TestRootInterface;

unsafe impl Interface for TestRootInterface {
    type Raw = margen_test_root;
    const NAME: &'static str = "TestRoot";
    unsafe fn retain(raw: *mut margen_test_root) {
        margen_test_root_retain(raw);
    }
    unsafe fn release(raw: *mut margen_test_root) {
        margen_test_root_release(raw);
    }
}

pub struct TestObjectInterface;

unsafe impl Interface for TestObjectInterface {
    type Raw = margen_test_object;
    const NAME: &'static str = "TestObject";
    unsafe fn retain(raw: *mut margen_test_object) {
        margen_test_object_retain(raw);
    }
    unsafe fn release(raw: *mut margen_test_object) {
        margen_test_object_release(raw);
    }
}

pub type TestRoot = Handle<TestRootInterface>;
pub type TestObject = Handle<TestObjectInterface>;

pub fn new_root() -> TestRoot {
    unsafe { TestRoot::from_owned(margen_test_root_new()) }.expect("a new root")
}

pub fn new_object(name: &str) -> Result<TestObject, DomException> {
    let mut result = std::ptr::null_mut();
    check(unsafe { margen_test_object_new(Str::new(name), &mut result) })?;
    Ok(unsafe { TestObject::from_owned(result) }.expect("a successful constructor returns an object"))
}

pub fn as_root(object: &TestObject) -> TestRoot {
    // An upcast: the same reference, typed as the ancestor.
    unsafe { object.clone().cast::<TestRootInterface>() }
}

pub fn downcast(root: &TestRoot) -> Option<TestObject> {
    // The checked downcast returns the same (borrowed) reference, so the wrapper adds one of its own.
    unsafe { TestObject::from_borrowed(margen_test_object_downcast(root.as_ptr())) }
}

pub fn name(object: &TestObject) -> String {
    unsafe { margen_test_object_name(object.as_ptr()) }.into_string()
}

pub fn set_name(object: &TestObject, name: &str) -> Result<(), DomException> {
    check(unsafe { margen_test_object_set_name(object.as_ptr(), Str::new(name)) })
}

pub fn nickname(object: &TestObject) -> Option<String> {
    unsafe { margen_test_object_nickname(object.as_ptr()) }.into_option()
}

pub fn set_nickname(object: &TestObject, nickname: Option<&str>) -> Result<(), DomException> {
    check(unsafe { margen_test_object_set_nickname(object.as_ptr(), Str::from_option(nickname)) })
}

pub fn name_parts(object: &TestObject) -> Result<Vec<String>, DomException> {
    let mut result = margen_string_array { items: std::ptr::null_mut(), len: 0 };
    check(unsafe { margen_test_object_name_parts(object.as_ptr(), &mut result) })?;
    Ok(unsafe { StringArray::from_raw(result) }.to_vec())
}

pub fn same_object(object: &TestObject) -> TestObject {
    unsafe { TestObject::from_owned(margen_test_object_self(object.as_ptr())) }.expect("self is never null")
}

pub fn ref_count(object: &TestObject) -> u32 {
    unsafe { margen_test_root_ref_count(object.as_ptr().cast()) }
}

pub fn live_objects() -> usize {
    unsafe { margen_test_live_objects() }
}

/// Set a closure as the object's callback. The closure gets a borrowed object and the fired value.
pub fn set_callback<F: Fn(&TestObject, i32) + 'static>(object: &TestObject, closure: F) {
    unsafe extern "C" fn invoke<F: Fn(&TestObject, i32) + 'static>(user_data: *mut c_void, object: *mut margen_test_object, value: i32) {
        callback::call::<F, _>(user_data, |closure| {
            // The argument is borrowed: take a reference of our own for the duration of the call.
            let object = TestObject::from_borrowed(object).expect("the callback's object is never null");
            closure(&object, value)
        })
    }
    let (user_data, free_user_data) = callback::into_user_data(closure);
    let callback = margen_test_callback { invoke: invoke::<F>, user_data, free_user_data };
    unsafe { margen_test_object_set_callback(object.as_ptr(), callback) }
}

pub fn clear_callback(object: &TestObject) {
    unsafe { margen_test_object_clear_callback(object.as_ptr()) }
}

pub fn fire(object: &TestObject, value: i32) -> Result<(), DomException> {
    check(unsafe { margen_test_object_fire(object.as_ptr(), value) })
}
