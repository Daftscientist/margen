//! [`Handle`]: an owned reference to an engine object, released when dropped.

use core::fmt;
use core::hash::{Hash, Hasher};
use core::marker::PhantomData;
use core::ptr::NonNull;

/// A WebIDL interface as the C ABI exposes it: an opaque handle type with its retain and release functions.
///
/// Generated bindings implement it once per interface:
///
/// ```text
/// pub enum margen_node {}
/// unsafe impl margen_abi::Interface for NodeInterface {
///     type Raw = margen_node;
///     const NAME: &'static str = "Node";
///     unsafe fn retain(raw: *mut margen_node) -> *mut margen_node { margen_node_retain(raw) }
///     unsafe fn release(raw: *mut margen_node) { margen_node_release(raw); }
/// }
/// ```
///
/// # Safety
/// For any live handle of type `Raw`, `retain` must add one reference and return the handle, or add none and return
/// null; `release` must drop one.
pub unsafe trait Interface: 'static {
    /// The opaque C type (`margen_node`).
    type Raw;
    /// The WebIDL name, for `Debug`.
    const NAME: &'static str;
    /// `margen_<interface>_retain`: null when no reference was taken.
    unsafe fn retain(raw: *mut Self::Raw) -> *mut Self::Raw;
    /// `margen_<interface>_release`.
    unsafe fn release(raw: *mut Self::Raw);
}

/// One reference to an engine object of interface `I`.
///
/// `Drop` releases it, `Clone` retains (a second reference to the same object), and `==` compares identity, as
/// `===` does in JavaScript. A handle is `Send` and `Sync`: any thread can use it, because a call made on a thread
/// other than the document thread is handed to the document thread, which runs it while the caller waits (`Threads`
/// in `margen/abi.h`). Callbacks the call causes run on the calling thread, so a closure given to the engine must be
/// `Send` when handles are shared between threads.
pub struct Handle<I: Interface> {
    raw: NonNull<I::Raw>,
    _marker: PhantomData<I>,
}

// SAFETY: every function that takes a handle hands the call to the document thread when it is made elsewhere, so
// using a handle from any thread, or from several at once, is the same as from one: the engine runs the calls one at a
// time. Reference counting is part of that (`retain` and `release` are calls like the others).
unsafe impl<I: Interface> Send for Handle<I> {}
unsafe impl<I: Interface> Sync for Handle<I> {}

impl<I: Interface> Handle<I> {
    /// Take ownership of a reference the engine returned (every handle a function returns is a new reference).
    /// `None` for a null pointer.
    ///
    /// # Safety
    /// `raw` must be null or a handle of interface `I` whose reference the caller owns and gives up here.
    pub unsafe fn from_owned(raw: *mut I::Raw) -> Option<Self> {
        NonNull::new(raw).map(|raw| Handle { raw, _marker: PhantomData })
    }

    /// Add a reference to a borrowed handle (a callback argument, say) and own that. `None` for null, and on a thread
    /// the engine cannot be reached from.
    ///
    /// # Safety
    /// `raw` must be null or a live handle of interface `I`.
    pub unsafe fn from_borrowed(raw: *mut I::Raw) -> Option<Self> {
        let raw = NonNull::new(I::retain(NonNull::new(raw)?.as_ptr()))?;
        Some(Handle { raw, _marker: PhantomData })
    }

    /// The raw handle, borrowed: pass it to C functions while `self` is alive.
    pub fn as_ptr(&self) -> *mut I::Raw {
        self.raw.as_ptr()
    }

    /// Give up ownership without releasing: the caller now owns the reference.
    pub fn into_raw(self) -> *mut I::Raw {
        let raw = self.raw.as_ptr();
        core::mem::forget(self);
        raw
    }

    /// The same reference as another interface of the same object. Casting never changes the reference count.
    ///
    /// # Safety
    /// The object must implement `J` (an ancestor interface always does; for a descendant, the engine's checked
    /// downcast must have said so). Handles of one inheritance tree share their address, so this is a pointer cast.
    pub unsafe fn cast<J: Interface>(self) -> Handle<J> {
        Handle { raw: self.into_raw_nonnull().cast(), _marker: PhantomData }
    }

    fn into_raw_nonnull(self) -> NonNull<I::Raw> {
        let raw = self.raw;
        core::mem::forget(self);
        raw
    }
}

impl<I: Interface> Drop for Handle<I> {
    fn drop(&mut self) {
        // SAFETY: the handle owns one reference, dropped exactly once here.
        unsafe { I::release(self.raw.as_ptr()) }
    }
}

impl<I: Interface> Clone for Handle<I> {
    /// Panics on a thread the engine cannot be reached from (another thread of the program is the document thread): a
    /// copy that took no reference would release one too many.
    fn clone(&self) -> Self {
        // SAFETY: the handle is live while `self` exists.
        let second = unsafe { I::retain(self.raw.as_ptr()) };
        assert!(!second.is_null(), "{} cloned on a thread the engine cannot be reached from", I::NAME);
        Handle { raw: self.raw, _marker: PhantomData }
    }
}

impl<I: Interface> PartialEq for Handle<I> {
    fn eq(&self, other: &Self) -> bool {
        self.raw == other.raw
    }
}

impl<I: Interface> Eq for Handle<I> {}

impl<I: Interface> Hash for Handle<I> {
    fn hash<H: Hasher>(&self, state: &mut H) {
        self.raw.hash(state)
    }
}

impl<I: Interface> fmt::Debug for Handle<I> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}({:p})", I::NAME, self.raw)
    }
}
