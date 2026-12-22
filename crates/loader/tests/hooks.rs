// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Hooks answer synchronously, later, from another thread, or as futures; the loader applies every answer on the
//! document thread when it polls.

use std::cell::RefCell;
use std::rc::Rc;
use std::sync::mpsc;
use std::time::Duration;

use loader::{hook, ErrorKind, Hook, Kind, Load, LoadResult, Loader, Reply, Request, Response};

fn css(body: &str) -> LoadResult {
    Ok(Response::ok("text/css", body))
}

#[test]
fn a_synchronous_hook_is_applied_at_the_next_poll_not_inside_start() {
    let load = Load::new(hook::from_fn(|request: &Request| css(&request.url)));
    let loader = load.loader();
    let seen = Rc::new(RefCell::new(Vec::new()));
    let sink = seen.clone();
    loader.start(Request::get("https://a.test/1.css", Kind::Style), move |result| sink.borrow_mut().push(result.unwrap().body));
    assert!(seen.borrow().is_empty(), "nothing is applied inside start()");
    assert_eq!(loader.pending(), 1);
    assert_eq!(loader.poll(), 1);
    assert_eq!(seen.borrow().as_slice(), [b"https://a.test/1.css".to_vec()]);
    assert_eq!(loader.pending(), 0);
}

#[test]
fn an_answer_may_start_more_loads_which_the_same_poll_waits_for() {
    // A style sheet whose answer starts its @import, as the engine does.
    let loader = Rc::new(Load::new(hook::from_fn(|request: &Request| css(&request.url))).loader());
    let order = Rc::new(RefCell::new(Vec::new()));
    let (inner_loader, inner_order) = (loader.clone(), order.clone());
    loader.start(Request::get("https://a.test/main.css", Kind::Style), move |_| {
        inner_order.borrow_mut().push("main");
        let deeper = inner_order.clone();
        inner_loader.start(Request::get("https://a.test/imported.css", Kind::Style), move |_| deeper.borrow_mut().push("imported"));
    });
    loader.wait();
    assert_eq!(*order.borrow(), ["main", "imported"]);
}

/// A hook that keeps every reply and answers it from another thread.
struct Threaded {
    sender: mpsc::Sender<(Request, Reply)>,
}

impl Hook for Threaded {
    fn load(&self, request: Request, reply: Reply) {
        self.sender.send((request, reply)).unwrap();
    }
}

#[test]
fn replies_answered_from_another_thread_are_applied_when_the_loader_waits() {
    let (sender, receiver) = mpsc::channel::<(Request, Reply)>();
    let worker = std::thread::spawn(move || {
        for (request, reply) in receiver {
            std::thread::sleep(Duration::from_millis(5));
            reply.send(css(&format!("/* {} */", request.url)));
        }
    });
    let loader = Load::new(Threaded { sender }).loader();
    let bodies = Rc::new(RefCell::new(Vec::new()));
    for name in ["a", "b", "c"] {
        let bodies = bodies.clone();
        loader.start(Request::get(format!("https://a.test/{name}.css"), Kind::Style), move |result| bodies.borrow_mut().push(String::from_utf8(result.unwrap().body).unwrap()));
    }
    assert!(loader.wait_for(Duration::from_secs(10)));
    let mut bodies = bodies.borrow().clone();
    bodies.sort();
    assert_eq!(bodies, ["/* https://a.test/a.css */", "/* https://a.test/b.css */", "/* https://a.test/c.css */"]);
    drop(loader);
    worker.join().unwrap();
}

#[test]
fn a_reply_dropped_unanswered_ends_the_load_as_cancelled() {
    struct Forgetful;
    impl Hook for Forgetful {
        fn load(&self, _: Request, _: Reply) {}
    }
    let error = hook::load_blocking(&Forgetful, Request::get("https://a.test/x.png", Kind::Image)).unwrap_err();
    assert_eq!(error.kind, ErrorKind::Cancelled);
}

#[test]
fn a_future_hook_is_polled_on_the_document_thread_until_it_answers() {
    // A future that is pending twice, woken by a thread each time, before it answers.
    let hook = hook::from_future(|request: Request| async move {
        for _ in 0..2 {
            YieldFromThread::default().await;
        }
        css(&request.url)
    });
    let loader = Load::new(hook).loader();
    let done = Rc::new(RefCell::new(None));
    let sink = done.clone();
    loader.start(Request::get("https://a.test/f.css", Kind::Style), move |result| *sink.borrow_mut() = Some(result));
    assert!(loader.wait_for(Duration::from_secs(10)));
    assert_eq!(done.borrow().as_ref().unwrap().as_ref().unwrap().body, b"https://a.test/f.css");
}

/// Pending once; a thread wakes it shortly after.
#[derive(Default)]
struct YieldFromThread {
    yielded: bool,
}

impl std::future::Future for YieldFromThread {
    type Output = ();
    fn poll(mut self: std::pin::Pin<&mut Self>, cx: &mut std::task::Context<'_>) -> std::task::Poll<()> {
        if self.yielded {
            return std::task::Poll::Ready(());
        }
        self.yielded = true;
        let waker = cx.waker().clone();
        std::thread::spawn(move || {
            std::thread::sleep(Duration::from_millis(2));
            waker.wake();
        });
        std::task::Poll::Pending
    }
}

#[test]
fn the_loaded_future_finishes_when_every_answer_is_applied() {
    let loader = Load::new(hook::from_fn(|request: &Request| css(&request.url))).loader();
    let count = Rc::new(RefCell::new(0));
    for i in 0..3 {
        let count = count.clone();
        loader.start(Request::get(format!("https://a.test/{i}.css"), Kind::Style), move |_| *count.borrow_mut() += 1);
    }
    block_on(loader.loaded());
    assert_eq!(*count.borrow(), 3);
}

#[test]
fn without_a_hook_every_request_is_refused_with_a_reason() {
    let loader = Loader::without_hook();
    let error = Rc::new(RefCell::new(None));
    let sink = error.clone();
    loader.start(Request::get("https://a.test/a.css", Kind::Style), move |result| *sink.borrow_mut() = result.err());
    loader.wait();
    let error = error.borrow().clone().unwrap();
    assert_eq!(error.kind, ErrorKind::Refused);
    assert!(error.message.contains("Load engine"), "{}", error.message);
}

#[test]
fn cancelled_requests_are_not_applied() {
    let loader = Load::new(hook::from_fn(|request: &Request| css(&request.url))).loader();
    let applied = Rc::new(RefCell::new(false));
    let sink = applied.clone();
    let id = loader.start(Request::get("https://a.test/a.css", Kind::Style), move |_| *sink.borrow_mut() = true);
    assert!(loader.cancel(id));
    assert!(!loader.cancel(id));
    loader.wait();
    assert!(!*applied.borrow());
}

/// A minimal executor: polls on this thread, parking between wake-ups.
fn block_on<F: std::future::Future>(future: F) -> F::Output {
    struct Unpark(std::thread::Thread);
    impl std::task::Wake for Unpark {
        fn wake(self: std::sync::Arc<Self>) {
            self.0.unpark();
        }
    }
    let waker = std::task::Waker::from(std::sync::Arc::new(Unpark(std::thread::current())));
    let mut context = std::task::Context::from_waker(&waker);
    let mut future = std::pin::pin!(future);
    loop {
        if let std::task::Poll::Ready(value) = future.as_mut().poll(&mut context) {
            return value;
        }
        std::thread::park_timeout(Duration::from_millis(50));
    }
}
