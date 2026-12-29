// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The host hook: the one way bytes reach the engine.
//!
//! A [`Hook`] gets each [`Request`] together with a [`Reply`] and answers through the reply, now or later, from any
//! thread. The engine applies answers on the document thread when it next polls (see [`crate::Loader`]), so a hook
//! may be synchronous (answer inside [`Hook::load`]), callback based (keep the reply, answer when the bytes arrive)
//! or a Rust future ([`from_future`]).
//!
//! A hook runs on whichever thread loads through it: for a window, the thread that waits for the page
//! (`window.loaded()`), never the engine's own (see [`crate::Session`]). Several windows can share a hook and load on
//! different threads, so a hook is [`Send`] and [`Sync`].

use alloc::boxed::Box;
use alloc::string::String;
use alloc::sync::Arc;
use alloc::task::Wake;
use alloc::vec::Vec;
use core::future::Future;
use core::pin::Pin;
use core::sync::atomic::{AtomicBool, Ordering};
use core::task::{Context, Poll, Waker};

use margen_platform::{Condvar, Mutex};

use crate::request::{ErrorKind, LoadError, LoadResult, Request};

/// Answers the engine's requests. See the [module documentation](self).
pub trait Hook: Send + Sync {
    /// Starts loading `request`. Answer exactly once through `reply` ([`Reply::send`]), now or later; dropping the
    /// reply unanswered ends the load with [`ErrorKind::Cancelled`].
    fn load(&self, request: Request, reply: Reply);

    /// Called on the thread that waits for answers, again and again while it waits: a hook with work of its own to do
    /// there (futures to poll, time limits to check) does it now. Returns whether anything moved on.
    fn poll(&self) -> bool {
        false
    }

    /// When the hook next needs [`Hook::poll`] even if no answer arrives (a time limit), on the platform's monotonic
    /// clock in nanoseconds ([`margen_platform::time::monotonic_nanos`]).
    fn next_deadline(&self) -> Option<u64> {
        None
    }
}

impl<H: Hook + ?Sized> Hook for Arc<H> {
    fn load(&self, request: Request, reply: Reply) {
        (**self).load(request, reply)
    }
    fn poll(&self) -> bool {
        (**self).poll()
    }
    fn next_deadline(&self) -> Option<u64> {
        (**self).next_deadline()
    }
}

impl<H: Hook + ?Sized> Hook for Box<H> {
    fn load(&self, request: Request, reply: Reply) {
        (**self).load(request, reply)
    }
    fn poll(&self) -> bool {
        (**self).poll()
    }
    fn next_deadline(&self) -> Option<u64> {
        (**self).next_deadline()
    }
}

/// Wakes whoever waits for answers. Every reply made for one loader shares one signal.
pub struct Signal {
    generation: Mutex<u64>,
    changed: Condvar,
    wake: Mutex<Option<Box<dyn Fn() + Send + Sync>>>,
    wakers: Mutex<Vec<Waker>>,
}

impl Signal {
    pub fn new() -> Arc<Signal> {
        Arc::new(Signal { generation: Mutex::new(0), changed: Condvar::new(), wake: Mutex::new(None), wakers: Mutex::new(Vec::new()) })
    }

    /// Also calls `wake` (from the thread that answered) whenever an answer arrives: a host's run loop uses it to
    /// schedule the engine's next poll.
    pub fn set_wake(&self, wake: Option<Box<dyn Fn() + Send + Sync>>) {
        *self.wake.lock() = wake;
    }

    /// The number of answers so far, to pass to [`Signal::wait`].
    pub fn generation(&self) -> u64 {
        *self.generation.lock()
    }

    pub(crate) fn notify(&self) {
        {
            let mut generation = self.generation.lock();
            *generation += 1;
        }
        self.changed.notify_all();
        if let Some(wake) = self.wake.lock().as_ref() {
            wake();
        }
        let wakers = core::mem::take(&mut *self.wakers.lock());
        for waker in wakers {
            waker.wake();
        }
    }

    /// Wakes `waker` at the next answer: for a future that waits for answers.
    pub fn register(&self, waker: &Waker) {
        let mut wakers = self.wakers.lock();
        if !wakers.iter().any(|w| w.will_wake(waker)) {
            wakers.push(waker.clone());
        }
    }

    /// Waits until an answer arrives after `seen` (a value of [`Signal::generation`]) or `timeout_nanos` pass.
    pub fn wait(&self, seen: u64, timeout_nanos: u64) {
        let generation = self.generation.lock();
        if *generation != seen {
            return;
        }
        let _ = self.changed.wait_timeout(generation, timeout_nanos);
    }
}

struct Slot {
    state: Mutex<SlotState>,
    signal: Option<Arc<Signal>>,
}

struct SlotState {
    result: Option<LoadResult>,
    answered: bool,
    waker: Option<Waker>,
}

/// The answering end of one request. It may be sent to another thread.
pub struct Reply {
    slot: Option<Arc<Slot>>,
}

/// The waiting end of one request, kept by whoever made it. It is a future, and can also be checked without one.
pub struct Pending {
    slot: Arc<Slot>,
}

/// A new request's two ends. Answers wake `signal`'s waiters.
pub fn channel(signal: Option<Arc<Signal>>) -> (Reply, Pending) {
    let slot = Arc::new(Slot { state: Mutex::new(SlotState { result: None, answered: false, waker: None }), signal });
    (Reply { slot: Some(slot.clone()) }, Pending { slot })
}

impl Reply {
    /// Answers the request. Only the first answer counts.
    pub fn send(mut self, result: LoadResult) {
        self.answer(result);
    }

    /// A new channel whose answers wake the same waiters as this reply's: for a hook that passes the request on to
    /// another hook and looks at the answer before answering itself.
    pub fn linked(&self) -> (Reply, Pending) {
        channel(self.signal())
    }

    /// What an answer wakes.
    pub(crate) fn signal(&self) -> Option<Arc<Signal>> {
        self.slot.as_ref().and_then(|slot| slot.signal.clone())
    }

    /// Whether the waiting end still wants an answer (it has not been dropped).
    pub fn is_wanted(&self) -> bool {
        self.slot.as_ref().is_some_and(|slot| Arc::strong_count(slot) > 1)
    }

    fn answer(&mut self, result: LoadResult) {
        let Some(slot) = self.slot.take() else { return };
        let waker = {
            let mut state = slot.state.lock();
            if state.answered {
                return;
            }
            state.answered = true;
            state.result = Some(result);
            state.waker.take()
        };
        if let Some(waker) = waker {
            waker.wake();
        }
        if let Some(signal) = &slot.signal {
            signal.notify();
        }
    }
}

impl Drop for Reply {
    fn drop(&mut self) {
        if self.slot.is_some() {
            self.answer(Err(LoadError::new(ErrorKind::Cancelled, "the hook dropped the request without answering it")));
        }
    }
}

impl Pending {
    /// Whether the answer has arrived (and has not been taken).
    pub fn is_ready(&self) -> bool {
        self.slot.state.lock().result.is_some()
    }

    /// The answer, if it has arrived. It is given once.
    pub fn take(&self) -> Option<LoadResult> {
        self.slot.state.lock().result.take()
    }
}

impl Future for Pending {
    type Output = LoadResult;

    fn poll(self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<LoadResult> {
        let mut state = self.slot.state.lock();
        if let Some(result) = state.result.take() {
            return Poll::Ready(result);
        }
        if state.answered {
            // Taken earlier through take(): a future polled after completion.
            return Poll::Ready(Err(LoadError::new(ErrorKind::Cancelled, "the answer was already taken")));
        }
        state.waker = Some(cx.waker().clone());
        Poll::Pending
    }
}

/// A hook from a function that answers at once.
///
/// ```
/// use loader::{hook, Kind, Request, Response};
/// let pages = hook::from_fn(|request: &Request| Ok(Response::ok("text/css", format!("/* {} */", request.url))));
/// let answer = hook::load_blocking(&pages, Request::get("https://example.com/a.css", Kind::Style)).unwrap();
/// assert_eq!(answer.body, b"/* https://example.com/a.css */");
/// ```
pub fn from_fn<F: Fn(&Request) -> LoadResult + Send + Sync>(function: F) -> FnHook<F> {
    FnHook(function)
}

/// See [`from_fn`].
pub struct FnHook<F>(F);

impl<F: Fn(&Request) -> LoadResult + Send + Sync> Hook for FnHook<F> {
    fn load(&self, request: Request, reply: Reply) {
        reply.send((self.0)(&request));
    }
}

/// A hook from an `async` function: each request's future is polled on the thread that waits for the answers, whenever
/// the future has been woken, so it needs no executor. A future that waits on another
/// executor's work (a Tokio task, a thread) is woken by it as usual.
///
/// ```
/// use loader::{hook, Kind, Request, Response};
/// let pages = hook::from_future(|request: Request| async move { Ok(Response::ok("text/plain", request.url.into_bytes())) });
/// let answer = hook::load_blocking(&pages, Request::get("https://example.com/", Kind::Other)).unwrap();
/// assert_eq!(answer.body, b"https://example.com/");
/// ```
pub fn from_future<F, Fut>(function: F) -> FutureHook<F>
where
    F: Fn(Request) -> Fut + Send + Sync,
    Fut: Future<Output = LoadResult> + Send + 'static,
{
    FutureHook { function, tasks: Mutex::new(Vec::new()) }
}

/// See [`from_future`].
pub struct FutureHook<F> {
    function: F,
    tasks: Mutex<Vec<Task>>,
}

struct Task {
    future: Pin<Box<dyn Future<Output = LoadResult> + Send>>,
    reply: Option<Reply>,
    woken: Arc<Woken>,
}

struct Woken {
    flag: AtomicBool,
    signal: Option<Arc<Signal>>,
}

impl Wake for Woken {
    fn wake(self: Arc<Self>) {
        self.wake_by_ref();
    }
    fn wake_by_ref(self: &Arc<Self>) {
        self.flag.store(true, Ordering::SeqCst);
        if let Some(signal) = &self.signal {
            signal.notify();
        }
    }
}

impl Task {
    /// Polls the future once if it was woken. True when it finished (and answered).
    fn run(&mut self) -> bool {
        if !self.woken.flag.swap(false, Ordering::SeqCst) {
            return false;
        }
        let waker = Waker::from(self.woken.clone());
        let mut context = Context::from_waker(&waker);
        match self.future.as_mut().poll(&mut context) {
            Poll::Ready(result) => {
                if let Some(reply) = self.reply.take() {
                    reply.send(result);
                }
                true
            }
            Poll::Pending => false,
        }
    }
}

impl<F, Fut> Hook for FutureHook<F>
where
    F: Fn(Request) -> Fut + Send + Sync,
    Fut: Future<Output = LoadResult> + Send + 'static,
{
    fn load(&self, request: Request, reply: Reply) {
        let signal = reply.signal();
        let mut task = Task { future: Box::pin((self.function)(request)), reply: Some(reply), woken: Arc::new(Woken { flag: AtomicBool::new(true), signal }) };
        if !task.run() {
            self.tasks.lock().push(task);
        }
    }

    fn poll(&self) -> bool {
        // Taken out of the lock while they run, so that a future may start another load through this hook.
        let mut tasks = core::mem::take(&mut *self.tasks.lock());
        let before = tasks.len();
        // A request nobody waits for any more (it was cancelled, or its time ran out) ends its future too.
        tasks.retain_mut(|task| task.reply.as_ref().is_some_and(Reply::is_wanted) && !task.run());
        let progressed = tasks.len() != before;
        let mut current = self.tasks.lock();
        tasks.append(&mut current);
        *current = tasks;
        progressed
    }
}

/// The hook of a program that gave none: refuses every request, saying how to give one. (`data:` URLs never reach a
/// hook; the engine decodes them itself.)
pub struct NoHook;

impl Hook for NoHook {
    fn load(&self, request: Request, reply: Reply) {
        let mut message = String::from("nothing is loaded without a load hook: give the window a Load engine with a hook to load ");
        message.push_str(&request.url);
        reply.send(Err(LoadError::new(ErrorKind::Refused, message)));
    }
}

/// Starts `request` on `hook` and gives its waiting end. Answers wake `signal`'s waiters.
pub fn start(hook: &dyn Hook, request: Request, signal: Option<Arc<Signal>>) -> Pending {
    let (reply, pending) = channel(signal);
    hook.load(request, reply);
    pending
}

/// Loads `request` through `hook` and waits for the answer, polling the hook while it waits: for tests and simple
/// programs. In the engine, the [`crate::Loader`] does this for every request of a page.
pub fn load_blocking(hook: &dyn Hook, request: Request) -> LoadResult {
    let signal = Signal::new();
    let pending = start(hook, request, Some(signal.clone()));
    loop {
        let seen = signal.generation();
        hook.poll();
        if let Some(result) = pending.take() {
            return result;
        }
        signal.wait(seen, wait_nanos(hook.next_deadline()));
    }
}

/// How long to wait for an answer before polling again: until the next deadline, at most 50 ms.
pub(crate) fn wait_nanos(deadline: Option<u64>) -> u64 {
    const MAX: u64 = 50_000_000;
    match deadline {
        Some(deadline) => deadline.saturating_sub(margen_platform::time::monotonic_nanos()).min(MAX),
        None => MAX,
    }
}
