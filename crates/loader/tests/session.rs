// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! A session between two threads: the "engine" only leaves requests and applies answers, the other thread runs the
//! hook. The hooks here are the ones a program can get wrong: they never answer, answer late, panic or call back.

use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering::SeqCst};
use std::sync::{Arc, Mutex, OnceLock};
use std::thread::ThreadId;
use std::time::Duration;

use loader::{hook, Asked, ErrorKind, Hook, Kind, Limits, Load, LoadResult, Loader, Reentered, Reply, Request, Response, Session};

fn css(url: &str) -> Request {
    Request::get(url, Kind::Style)
}

/// What the page's requests ended with, in order.
type Answers = Rc<RefCell<Vec<LoadResult>>>;

fn start(loader: &Loader, url: &str) -> Answers {
    let answers = Answers::default();
    let sink = answers.clone();
    loader.start(css(url), move |result| sink.borrow_mut().push(result));
    answers
}

/// As a window waits for its page, with both sides on this thread.
fn finish(session: &Session, loader: &Loader) {
    for _ in 0..1000 {
        let seen = session.signal().generation();
        session.ask().unwrap();
        loader.poll();
        if loader.pending() == 0 {
            return;
        }
        session.signal().wait(seen, session.wait_nanos());
    }
    panic!("the page did not finish");
}

#[test]
fn the_hook_runs_on_the_thread_that_asks_not_on_the_engine_s() {
    let ran_on = Arc::new(OnceLock::<ThreadId>::new());
    let sink = ran_on.clone();
    let session = Arc::new(Session::new(&Load::new(hook::from_fn(move |_: &Request| {
        sink.set(std::thread::current().id()).unwrap();
        Ok(Response::ok("text/css", "p {}"))
    }))));
    let engine_session = session.clone();
    let (requested, requests) = std::sync::mpsc::channel();
    let engine = std::thread::spawn(move || {
        let loader = engine_session.loader();
        let answers = start(&loader, "https://a.example/a.css");
        assert_eq!(loader.poll(), 0, "the engine's poll does not run the hook");
        requested.send(()).unwrap();
        loader.wait();
        let loaded = answers.borrow()[0].is_ok();
        loaded
    });
    requests.recv().unwrap();
    assert!(session.has_requests());
    assert_eq!(session.ask(), Ok(Asked::Moved));
    assert!(engine.join().unwrap());
    assert_eq!(ran_on.get(), Some(&std::thread::current().id()));
}

/// Keeps its replies and never answers.
#[derive(Default)]
struct Silent(Mutex<Vec<Reply>>);

impl Hook for Silent {
    fn load(&self, _: Request, reply: Reply) {
        self.0.lock().unwrap().push(reply);
    }
}

#[test]
fn a_hook_that_never_answers_is_ended_by_the_time_limit() {
    let load = Load::new(Silent::default()).limits(Limits { request_timeout: Some(Duration::from_millis(30)), ..Limits::safe_defaults() });
    let session = Session::new(&load);
    let loader = session.loader();
    let answers = start(&loader, "https://a.example/a.css");
    finish(&session, &loader);
    assert_eq!(answers.borrow()[0].as_ref().unwrap_err().kind, ErrorKind::Timeout);
}

#[test]
fn an_answer_after_the_time_limit_or_the_window_changes_nothing() {
    let silent = Arc::new(Silent::default());
    let load = Load::shared(silent.clone()).limits(Limits { request_timeout: Some(Duration::from_millis(1)), ..Limits::safe_defaults() });
    let session = Session::new(&load);
    let loader = session.loader();
    let answers = start(&loader, "https://a.example/a.css");
    finish(&session, &loader);
    let late = silent.0.lock().unwrap().pop().unwrap();
    assert!(!late.is_wanted());
    late.send(Ok(Response::ok("text/css", "late")));
    loader.poll();
    assert_eq!(answers.borrow().len(), 1);

    // The same when the window goes first: the reply outlives the session and its loader.
    let unanswered = start(&loader, "https://a.example/b.css");
    session.ask().unwrap();
    let after = silent.0.lock().unwrap().pop().unwrap();
    session.close();
    drop(loader);
    drop(session);
    assert!(unanswered.borrow().is_empty(), "a request that is given up is dropped without an answer");
    after.send(Ok(Response::ok("text/css", "after")));
}

#[test]
fn a_closed_session_refuses_what_its_document_still_asks_for() {
    let count = Arc::new(AtomicU32::new(0));
    let counter = count.clone();
    let session = Session::new(&Load::new(hook::from_fn(move |_: &Request| {
        counter.fetch_add(1, SeqCst);
        Ok(Response::ok("text/css", ""))
    })));
    let loader = session.loader();
    let waiting = start(&loader, "https://a.example/waiting.css");
    session.close();
    let late = start(&loader, "https://a.example/late.css");
    loader.poll();
    assert_eq!(waiting.borrow()[0].as_ref().unwrap_err().kind, ErrorKind::Cancelled);
    assert_eq!(late.borrow()[0].as_ref().unwrap_err().kind, ErrorKind::Refused);
    assert_eq!(session.ask(), Ok(Asked::Idle));
    assert_eq!(count.load(SeqCst), 0);
}

#[test]
fn a_hook_that_asks_for_its_own_page_is_told_so() {
    let session = Arc::new(OnceLock::<Arc<Session>>::new());
    let inner = session.clone();
    let told = Arc::new(AtomicBool::new(false));
    let sink = told.clone();
    let made = Arc::new(Session::new(&Load::new(hook::from_fn(move |_: &Request| {
        let session = inner.get().unwrap();
        sink.store(session.is_asking_here() && session.ask() == Err(Reentered), SeqCst);
        Ok(Response::ok("text/css", ""))
    }))));
    let _ = session.set(made.clone());
    let loader = made.loader();
    let answers = start(&loader, "https://a.example/a.css");
    finish(&made, &loader);
    assert!(told.load(SeqCst));
    assert!(answers.borrow()[0].is_ok());
    assert!(!made.is_asking_here());
}

#[test]
fn a_hook_that_panics_leaves_the_session_usable() {
    let session = Session::new(&Load::new(hook::from_fn(|request: &Request| {
        assert!(!request.url.ends_with("bad.css"), "a bug in the hook");
        Ok(Response::ok("text/css", ""))
    })));
    let loader = session.loader();
    let bad = start(&loader, "https://a.example/bad.css");
    let good = start(&loader, "https://a.example/good.css");
    assert!(std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| session.ask())).is_err());
    finish(&session, &loader);
    assert_eq!(bad.borrow()[0].as_ref().unwrap_err().kind, ErrorKind::Cancelled);
    assert!(good.borrow()[0].is_ok());
}

#[test]
fn the_safe_limits_hold_a_page_that_asks_without_end() {
    let session = Session::new(&Load::new(hook::from_fn(|_: &Request| Ok(Response::ok("text/css", "")))).limits(Limits { requests: Some(3), ..Limits::safe_defaults() }));
    let loader = session.loader();
    let answers: Vec<_> = (0..5).map(|n| start(&loader, &format!("https://a.example/{n}.css"))).collect();
    finish(&session, &loader);
    let kinds: Vec<_> = answers.iter().map(|answer| answer.borrow()[0].as_ref().err().map(|error| error.kind)).collect();
    assert_eq!(kinds, [None, None, None, Some(ErrorKind::LimitExceeded), Some(ErrorKind::LimitExceeded)]);
}

#[test]
fn two_threads_may_wait_for_one_page() {
    // The first thread is inside a slow hook when the second asks: the second does not run the hook, and is woken.
    let session = Arc::new(Session::new(&Load::new(hook::from_fn(|_: &Request| {
        std::thread::sleep(Duration::from_millis(50));
        Ok(Response::ok("text/css", ""))
    }))));
    let loader = session.loader();
    let answers = start(&loader, "https://a.example/a.css");
    let first = session.clone();
    let first = std::thread::spawn(move || first.ask());
    while session.has_requests() {
        std::thread::yield_now();
    }
    finish(&session, &loader);
    assert!(answers.borrow()[0].is_ok());
    assert_eq!(first.join().unwrap(), Ok(Asked::Moved));
}

#[test]
fn a_thread_that_asks_during_a_hook_call_is_told_so() {
    // The hook is inside its first request, and a second one waits: asking again gives it to nobody, so the thread must wait
    // for the signal instead of asking until the queue is empty.
    let (entered, inside) = std::sync::mpsc::channel();
    let (go_on, wait) = std::sync::mpsc::channel::<()>();
    let (entered, wait) = (Mutex::new(entered), Mutex::new(wait));
    let session = Arc::new(Session::new(&Load::new(hook::from_fn(move |request: &Request| {
        if request.url.ends_with("first.css") {
            entered.lock().unwrap().send(()).unwrap();
            wait.lock().unwrap().recv().unwrap();
        }
        Ok(Response::ok("text/css", ""))
    }))));
    let loader = session.loader();
    let answers = [start(&loader, "https://a.example/first.css"), start(&loader, "https://a.example/second.css")];
    let first = session.clone();
    let first = std::thread::spawn(move || first.ask());
    inside.recv().unwrap();
    let seen = session.signal().generation();
    assert_eq!(session.ask(), Ok(Asked::ByAnotherThread));
    assert!(session.has_requests());
    go_on.send(()).unwrap();
    session.signal().wait(seen, Duration::from_secs(60).as_nanos() as u64);
    assert_eq!(first.join().unwrap(), Ok(Asked::Moved));
    finish(&session, &loader);
    assert!(answers.iter().all(|answer| answer.borrow()[0].is_ok()));
}
