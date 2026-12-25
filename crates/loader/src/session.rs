// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The requests of one window on their way from the engine's thread to the program's, and the answers back.
//!
//! The engine runs on a thread of its own, and every call a program makes is handed to it. If the engine called the
//! hook itself, a hook that uses the window, or waits for a thread that does, would wait for an engine that is waiting
//! for the hook. So the engine only leaves its requests here ([`Session::loader`]), and the thread that waits for the
//! page takes them out and gives them to the hook ([`Session::ask`]) while the engine is free.

use alloc::collections::VecDeque;
use alloc::sync::Arc;

use margen_platform::{thread, Mutex};

use crate::controls::Controls;
use crate::hook::{self, Hook, Reply, Signal};
use crate::loader::{Load, Loader};
use crate::request::{ErrorKind, LoadError, Request};

/// The loading of one window's page. See the module documentation.
///
/// ```
/// use loader::{hook, Kind, Load, Request, Response, Session};
/// use std::{cell::Cell, rc::Rc};
///
/// let session = Session::new(&Load::new(hook::from_fn(|_: &Request| Ok(Response::ok("text/css", "p { color: green }")))));
/// // On the engine's thread:
/// let loader = session.loader();
/// let loaded = Rc::new(Cell::new(false));
/// let done = loaded.clone();
/// loader.start(Request::get("https://example.com/a.css", Kind::Style), move |answer| done.set(answer.is_ok()));
/// loader.poll();
/// assert!(!loaded.get()); // the hook has not been asked yet
/// // On the program's:
/// session.ask().unwrap();
/// // And on the engine's again:
/// loader.poll();
/// assert!(loaded.get());
/// ```
pub struct Session {
    /// The program's hook within the window's limits.
    hook: Controls,
    outbox: Arc<Outbox>,
    signal: Arc<Signal>,
    asking: Mutex<Asking>,
}

/// The requests the engine made and the hook has not been given. The engine's hook: it only keeps them.
struct Outbox {
    requests: Mutex<Waiting>,
}

struct Waiting {
    queue: VecDeque<(Request, Reply)>,
    /// Set when the window is gone: whatever its document still asks for is refused.
    closed: bool,
}

/// Who is giving requests to the hook now. One thread at a time does, so a hook gets one window's requests in order.
#[derive(Default)]
struct Asking {
    thread: Option<u64>,
    /// Another thread came meanwhile and waits; it is woken when this one is done.
    others_wait: bool,
}

/// What [`Session::ask`] did.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Asked {
    /// The hook was given requests, or went on with those it has.
    Moved,
    /// The hook had nothing to do.
    Idle,
    /// Another thread is giving requests to the hook now. [`Session::signal`] is notified when it is done, so wait for that.
    ByAnotherThread,
}

/// [`Session::ask`] was called by the hook itself: it would wait for its own answer.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Reentered;

impl Session {
    /// A session for one window that loads as `load` says, within its limits. The hook decides which addresses may be
    /// loaded: private ones are not refused here, because only the program knows what its hook serves (put the hook in
    /// [`Controls`] to refuse them).
    pub fn new(load: &Load) -> Session {
        Session {
            hook: Controls::new(load.hook().clone()).allow_private_addresses(true).limits(load.current_limits()),
            outbox: Arc::new(Outbox { requests: Mutex::new(Waiting { queue: VecDeque::new(), closed: false }) }),
            signal: Signal::new(),
            asking: Mutex::new(Asking::default()),
        }
    }

    /// The document's side: a loader that leaves its requests in this session. For the document thread.
    pub fn loader(&self) -> Loader {
        Loader::with_signal(self.outbox.clone(), self.signal.clone())
    }

    /// What an answer, from any thread, wakes.
    pub fn signal(&self) -> &Arc<Signal> {
        &self.signal
    }

    /// Whether the hook has requests it has not been given yet.
    pub fn has_requests(&self) -> bool {
        !self.outbox.requests.lock().queue.is_empty()
    }

    /// Gives the hook the requests that wait, and lets it work on those it has ([`Hook::poll`]). It calls the hook on this
    /// thread, so never call it while the engine waits for this thread.
    ///
    /// When another thread is doing the same for this window, it returns [`Asked::ByAnotherThread`] at once: that thread
    /// gives the hook every request that waits. Fails when the hook itself calls it.
    pub fn ask(&self) -> Result<Asked, Reentered> {
        let me = thread::current_id();
        {
            let mut asking = self.asking.lock();
            match asking.thread {
                Some(thread) if thread == me => return Err(Reentered),
                Some(_) => {
                    asking.others_wait = true;
                    return Ok(Asked::ByAnotherThread);
                }
                None => asking.thread = Some(me),
            }
        }
        // Also when a hook panics.
        struct Done<'a>(&'a Session);
        impl Drop for Done<'_> {
            fn drop(&mut self) {
                let asking = core::mem::take(&mut *self.0.asking.lock());
                if asking.others_wait {
                    self.0.signal.notify();
                }
            }
        }
        let _done = Done(self);
        let mut moved = false;
        loop {
            // Taken in a statement of its own: the lock is not held while the hook runs.
            let next = self.outbox.requests.lock().queue.pop_front();
            let Some((request, reply)) = next else { break };
            // The engine gave the request up before the hook saw it.
            if reply.is_wanted() {
                self.hook.load(request, reply);
                moved = true;
            }
        }
        Ok(if self.hook.poll() || moved { Asked::Moved } else { Asked::Idle })
    }

    /// Whether the calling thread is inside [`Session::ask`]: it is the hook.
    pub fn is_asking_here(&self) -> bool {
        self.asking.lock().thread == Some(thread::current_id())
    }

    /// How long to wait for an answer before [`Session::ask`] again, in nanoseconds: until the hook's next time limit,
    /// at most 50 ms.
    pub fn wait_nanos(&self) -> u64 {
        hook::wait_nanos(self.hook.next_deadline())
    }

    /// The page has everything it asked for: its time limit starts again with the next request.
    pub fn page_loaded(&self) {
        self.hook.restart_page_clock();
    }

    /// The window is gone: requests that wait end as cancelled, and later ones are refused.
    pub fn close(&self) {
        let waiting = {
            let mut requests = self.outbox.requests.lock();
            requests.closed = true;
            core::mem::take(&mut requests.queue)
        };
        drop(waiting);
    }
}

impl Hook for Outbox {
    fn load(&self, request: Request, reply: Reply) {
        let mut requests = self.requests.lock();
        if requests.closed {
            drop(requests);
            return reply.send(Err(LoadError::new(ErrorKind::Refused, "the window is closed, so its document loads nothing more")));
        }
        let signal = reply.signal();
        requests.queue.push_back((request, reply));
        drop(requests);
        if let Some(signal) = signal {
            signal.notify();
        }
    }
}
