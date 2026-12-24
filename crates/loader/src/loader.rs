// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The engine's side of loading: one [`Loader`] per document keeps the requests the document is waiting for and
//! applies each answer, on the document thread, when it is polled.

use alloc::boxed::Box;
use alloc::sync::Arc;
use alloc::vec::Vec;
use core::cell::{Cell, RefCell};
use core::future::Future;
use core::pin::Pin;
use core::task::{Context, Poll};
use core::time::Duration;

use crate::controls::Limits;
use crate::hook::{self, Hook, NoHook, Pending, Signal};
use crate::request::{LoadResult, Request};

/// The `Load` engine of a window: the host's hook, whether the engine enforces CORS and the page's
/// Content-Security-Policy (both on by default, as in a browser), and limits on what the page may load.
#[derive(Clone)]
pub struct Load {
    hook: Arc<dyn Hook>,
    cors: bool,
    csp: bool,
    limits: Limits,
}

impl core::fmt::Debug for Load {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.debug_struct("Load").field("cors", &self.cors).field("csp", &self.csp).field("limits", &self.limits).finish_non_exhaustive()
    }
}

impl Load {
    /// Loads through `hook`, with CORS and CSP enforced and the limits of [`Limits::safe_defaults`].
    pub fn new(hook: impl Hook + 'static) -> Load {
        Load::shared(Arc::new(hook))
    }

    /// Loads through a hook that is shared with other windows or kept by the program (to read a log, for example).
    pub fn shared(hook: Arc<dyn Hook>) -> Load {
        Load { hook, cors: true, csp: true, limits: Limits::safe_defaults() }
    }

    /// `cors(false)` uses cross-origin responses without the CORS check (a cross-origin font without
    /// `Access-Control-Allow-Origin` then loads, which no browser would do).
    pub fn cors(mut self, enforce: bool) -> Load {
        self.cors = enforce;
        self
    }

    /// `csp(false)` ignores the page's Content-Security-Policy.
    pub fn csp(mut self, enforce: bool) -> Load {
        self.csp = enforce;
        self
    }

    /// Replaces the limits on what one window may load ([`Limits::safe_defaults`]). `None` in a field is no limit:
    /// start from the defaults to change one of them, `Limits { requests: Some(50), ..Limits::safe_defaults() }`.
    pub fn limits(mut self, limits: Limits) -> Load {
        self.limits = limits;
        self
    }

    pub fn current_limits(&self) -> Limits {
        self.limits
    }

    pub fn enforces_cors(&self) -> bool {
        self.cors
    }

    pub fn enforces_csp(&self) -> bool {
        self.csp
    }

    pub fn hook(&self) -> &Arc<dyn Hook> {
        &self.hook
    }

    /// A loader for one document.
    pub fn loader(&self) -> Loader {
        Loader::new(self.hook.clone())
    }
}

/// The requests of one document: started with a function to call with the answer, which runs on the document thread
/// inside [`Loader::poll`]. That function may start more requests (a style sheet's `@import`s), which the same poll
/// goes on to wait for.
pub struct Loader {
    hook: Arc<dyn Hook>,
    signal: Arc<Signal>,
    flights: RefCell<Vec<Flight>>,
    next_id: Cell<u64>,
}

struct Flight {
    id: u64,
    pending: Pending,
    done: Box<dyn FnOnce(LoadResult)>,
}

impl Loader {
    pub fn new(hook: Arc<dyn Hook>) -> Loader {
        Loader::with_signal(hook, Signal::new())
    }

    /// A loader whose answers wake the waiters of `signal`.
    pub fn with_signal(hook: Arc<dyn Hook>, signal: Arc<Signal>) -> Loader {
        Loader { hook, signal, flights: RefCell::new(Vec::new()), next_id: Cell::new(1) }
    }

    /// A loader with no hook: every request is refused, saying how to give a hook.
    pub fn without_hook() -> Loader {
        Loader::new(Arc::new(NoHook))
    }

    /// What wakes waiters when an answer arrives. [`Signal::set_wake`] connects it to a host's run loop.
    pub fn signal(&self) -> &Arc<Signal> {
        &self.signal
    }

    /// Asks the hook for `request`; `done` gets the answer inside a later [`Loader::poll`] (never inside this call,
    /// even when the hook answers at once). Returns the request's number, for [`Loader::cancel`].
    pub fn start(&self, request: Request, done: impl FnOnce(LoadResult) + 'static) -> u64 {
        let id = self.next_id.get();
        self.next_id.set(id + 1);
        let pending = hook::start(&*self.hook, request, Some(self.signal.clone()));
        self.flights.borrow_mut().push(Flight { id, pending, done: Box::new(done) });
        id
    }

    /// Gives up request `id`: its function is dropped without being called. False if it already finished.
    pub fn cancel(&self, id: u64) -> bool {
        let mut flights = self.flights.borrow_mut();
        let Some(index) = flights.iter().position(|flight| flight.id == id) else { return false };
        let flight = flights.remove(index);
        drop(flights);
        drop(flight);
        true
    }

    /// Requests still waiting for an answer.
    pub fn pending(&self) -> usize {
        self.flights.borrow().len()
    }

    /// Lets the hook work, then calls the function of every request that has its answer, and repeats while that
    /// starts requests the hook answers at once. Returns how many answers were applied.
    pub fn poll(&self) -> usize {
        let mut applied = 0;
        loop {
            self.hook.poll();
            let ready: Vec<Flight> = {
                let mut flights = self.flights.borrow_mut();
                let mut ready = Vec::new();
                let mut index = 0;
                while index < flights.len() {
                    if flights[index].pending.is_ready() {
                        ready.push(flights.remove(index));
                    } else {
                        index += 1;
                    }
                }
                ready
            };
            if ready.is_empty() {
                return applied;
            }
            for flight in ready {
                if let Some(result) = flight.pending.take() {
                    (flight.done)(result);
                    applied += 1;
                }
            }
        }
    }

    /// Polls until no request is waiting. Returns at once when none is.
    pub fn wait(&self) {
        self.wait_until(None);
    }

    /// Polls until no request is waiting or `timeout` has passed. Returns whether none is waiting.
    pub fn wait_for(&self, timeout: Duration) -> bool {
        let deadline = margen_platform::time::monotonic_nanos().saturating_add(u64::try_from(timeout.as_nanos()).unwrap_or(u64::MAX));
        self.wait_until(Some(deadline))
    }

    fn wait_until(&self, deadline: Option<u64>) -> bool {
        loop {
            let seen = self.signal.generation();
            self.poll();
            if self.pending() == 0 {
                return true;
            }
            let now = margen_platform::time::monotonic_nanos();
            if deadline.is_some_and(|deadline| now >= deadline) {
                return false;
            }
            let next = [self.hook.next_deadline(), deadline].into_iter().flatten().min();
            self.signal.wait(seen, hook::wait_nanos(next));
        }
    }

    /// A future that is ready when no request is waiting. It polls the loader each time it is polled and is woken
    /// by every answer. Time limits of a hook (see [`crate::Limits`]) are checked only when something polls; with
    /// time limits, prefer [`Loader::wait`], or poll again from a timer of your executor.
    pub fn loaded(&self) -> Loaded<'_> {
        Loaded { loader: self }
    }
}

/// See [`Loader::loaded`].
pub struct Loaded<'a> {
    loader: &'a Loader,
}

impl Future for Loaded<'_> {
    type Output = ();

    fn poll(self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<()> {
        self.loader.signal.register(cx.waker());
        self.loader.poll();
        if self.loader.pending() == 0 {
            Poll::Ready(())
        } else {
            Poll::Pending
        }
    }
}
