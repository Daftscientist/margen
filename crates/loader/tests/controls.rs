// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The controls wrapper: allow and deny rules, private-address blocking, limits, the cache and the log.

use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicU32, AtomicU64, Ordering::SeqCst};
use std::sync::{Arc, Mutex};
use std::time::Duration;

use loader::{hook, Cache, Controls, ErrorKind, Hook, Kind, Limits, Outcome, Reply, Request, Response};

/// A hook that answers every request with its URL as the body, and counts the requests that reach it.
fn echo(count: Arc<AtomicU32>) -> impl Hook {
    hook::from_fn(move |request: &Request| {
        count.fetch_add(1, SeqCst);
        Ok(Response::ok("text/plain", request.url.clone()))
    })
}

fn get(controls: &Controls, url: &str, kind: Kind) -> loader::LoadResult {
    hook::load_blocking(controls, Request::get(url, kind))
}

#[test]
fn deny_rules_win_over_allow_rules_and_allow_lists_are_closed() {
    let count = Arc::new(AtomicU32::new(0));
    let controls = Controls::new(echo(count.clone()))
        .allow(Rule::new().host("example.com"))
        .allow(Rule::new().host("*.fonts.example").kind(Kind::Font))
        .deny(Rule::new().url("https://example.com/private/*"));
    assert!(get(&controls, "https://example.com/a.css", Kind::Style).is_ok());
    assert!(get(&controls, "https://cdn.fonts.example/a.woff2", Kind::Font).is_ok());
    // The font host is allowed for fonts only.
    assert_eq!(get(&controls, "https://cdn.fonts.example/a.png", Kind::Image).unwrap_err().kind, ErrorKind::Refused);
    // Not on the allow list.
    let refused = get(&controls, "https://other.example/a.css", Kind::Style).unwrap_err();
    assert_eq!(refused.kind, ErrorKind::Refused);
    assert!(refused.message.contains("no allow rule"), "{}", refused.message);
    // Denied although allowed by host.
    let denied = get(&controls, "https://example.com/private/key.css", Kind::Style).unwrap_err();
    assert!(denied.message.contains("deny rule 1"), "{}", denied.message);
    assert_eq!(count.load(SeqCst), 2, "refused requests never reach the hook");
}

use loader::Rule;

#[test]
fn rules_match_by_scheme_and_kind() {
    let count = Arc::new(AtomicU32::new(0));
    let controls = Controls::new(echo(count.clone())).deny(Rule::new().scheme("http")).deny(Rule::new().kind(Kind::Image));
    assert!(get(&controls, "https://a.example/x.css", Kind::Style).is_ok());
    assert!(get(&controls, "HTTP://a.example/x.css", Kind::Style).is_err());
    assert!(get(&controls, "https://a.example/x.png", Kind::Image).is_err());
    assert_eq!(count.load(SeqCst), 1);
}

#[test]
fn private_and_local_addresses_are_blocked_by_default() {
    let count = Arc::new(AtomicU32::new(0));
    let controls = Controls::new(echo(count.clone()));
    for url in [
        "http://127.0.0.1/a.css",
        "http://localhost:8080/a.css",
        "http://10.0.0.5/a.css",
        "http://192.168.1.1/a.css",
        "http://169.254.169.254/latest/meta-data/",
        "http://metadata.google.internal/computeMetadata/v1/",
        "http://[::1]/a.css",
        "http://[fd12::1]/a.css",
        "http://2130706433/a.css",
    ] {
        let error = get(&controls, url, Kind::Style).unwrap_err();
        assert_eq!(error.kind, ErrorKind::Refused, "{url}");
        assert!(error.message.contains("private and local addresses are refused"), "{url}: {}", error.message);
    }
    assert_eq!(count.load(SeqCst), 0);
    assert!(get(&controls, "https://93.184.216.34/a.css", Kind::Style).is_ok());

    let allowed = Controls::new(echo(count.clone())).allow_private_addresses(true);
    assert!(get(&allowed, "http://127.0.0.1/a.css", Kind::Style).is_ok());
}

#[test]
fn limits_on_bytes_requests_and_redirects() {
    let count = Arc::new(AtomicU32::new(0));
    let controls = Controls::new(echo(count.clone())).limits(Limits { response_bytes: Some(30), total_bytes: Some(50), requests: Some(4), redirects: Some(1), ..Limits::default() });
    // 24 bytes each.
    assert!(get(&controls, "https://a.example/1.css", Kind::Style).is_ok());
    let error = get(&controls, "https://a.example/a-very-long-name-that-is-over.css", Kind::Style).unwrap_err();
    assert_eq!(error.kind, ErrorKind::LimitExceeded);
    assert!(error.message.contains("per response"), "{}", error.message);
    assert!(get(&controls, "https://a.example/2.css", Kind::Style).is_ok());
    // 48 bytes so far: the next one would pass 50.
    let error = get(&controls, "https://a.example/3.css", Kind::Style).unwrap_err();
    assert!(error.message.contains("total"), "{}", error.message);
    // That was the fourth request, the last one allowed.
    let error = get(&controls, "https://a.example/4.css", Kind::Style).unwrap_err();
    assert!(error.message.contains("requests"), "{}", error.message);
    assert_eq!(controls.request_count(), 5);

    let redirects = Controls::new(echo(count)).limits(Limits { redirects: Some(1), ..Limits::default() });
    let mut request = Request::get("https://a.example/r", Kind::Style);
    request.redirects = 2;
    let error = hook::load_blocking(&redirects, request).unwrap_err();
    assert!(error.message.contains("redirects"), "{}", error.message);
}

/// A hook that answers only when told to, and a clock the test moves.
#[derive(Default)]
struct Manual {
    replies: Mutex<Vec<(Request, Reply)>>,
}

impl Hook for Manual {
    fn load(&self, request: Request, reply: Reply) {
        self.replies.lock().unwrap().push((request, reply));
    }
}

#[test]
fn concurrency_limit_queues_requests_and_time_limits_end_them() {
    let manual = Arc::new(Manual::default());
    let now = Arc::new(AtomicU64::new(0));
    let clock = now.clone();
    let controls = Arc::new(
        Controls::new(manual.clone())
            .limits(Limits { concurrent: Some(2), request_timeout: Some(Duration::from_millis(100)), page_timeout: Some(Duration::from_millis(250)), ..Limits::default() })
            .clock(move || clock.load(SeqCst)),
    );
    let loader = loader::Load::shared(controls.clone()).loader();
    let results = Rc::new(RefCell::new(Vec::new()));
    for i in 0..3 {
        let results = results.clone();
        loader.start(Request::get(format!("https://a.example/{i}"), Kind::Image), move |result| results.borrow_mut().push((i, result.map(|r| r.status).map_err(|e| e.kind))));
    }
    loader.poll();
    assert_eq!(manual.replies.lock().unwrap().len(), 2, "the third waits for room");
    // The first is answered; the third starts.
    let (_, reply) = manual.replies.lock().unwrap().remove(0);
    reply.send(Ok(Response::with_status(200, "")));
    loader.poll();
    assert_eq!(manual.replies.lock().unwrap().len(), 2);
    // 100 ms on: the second (started at 0) times out; the third started at 0 too (when the first was answered).
    now.store(100_000_000, SeqCst);
    loader.poll();
    let mut got = results.borrow().clone();
    got.sort_by_key(|(i, _)| *i);
    assert_eq!(got, [(0, Ok(200)), (1, Err(ErrorKind::Timeout)), (2, Err(ErrorKind::Timeout))]);
    // After the page's time limit nothing new is made.
    now.store(300_000_000, SeqCst);
    let error = hook::load_blocking(&*controls, Request::get("https://a.example/late", Kind::Image)).unwrap_err();
    assert_eq!(error.kind, ErrorKind::Timeout);
    assert!(error.message.contains("page"), "{}", error.message);
}

#[test]
fn a_shared_cache_serves_a_second_window_without_a_second_load() {
    let count = Arc::new(AtomicU32::new(0));
    let cache = Cache::new();
    let first = Controls::new(echo(count.clone())).cache(&cache);
    let second = Controls::new(echo(count.clone())).cache(&cache);
    assert!(get(&first, "https://a.example/font.woff2", Kind::Font).is_ok());
    assert_eq!(get(&second, "https://a.example/font.woff2", Kind::Font).unwrap().body, b"https://a.example/font.woff2");
    assert_eq!(count.load(SeqCst), 1);
    assert_eq!(second.log()[0].outcome, Outcome::Loaded { status: 200, bytes: 28, from_cache: true });
    assert_eq!(cache.len(), 1);
}

#[test]
fn no_store_responses_and_errors_are_not_cached() {
    let cache = Cache::new();
    let mut response = Response::ok("text/css", "x");
    response.set_header("Cache-Control", "private, no-store");
    let request = Request::get("https://a.example/", Kind::Style);
    assert!(!cache.insert(&request, &response));
    assert!(!cache.insert(&request, &Response::with_status(404, "")));
    let limited = Cache::with_limit(3);
    assert!(limited.insert(&Request::get("https://a.example/1", Kind::Style), &Response::ok("text/css", "aa")));
    assert!(limited.insert(&Request::get("https://a.example/2", Kind::Style), &Response::ok("text/css", "bb")));
    assert_eq!(limited.len(), 1, "the oldest is dropped to stay within the limit");
    assert!(limited.get(&Request::get("https://a.example/2", Kind::Style)).is_some());
}

#[test]
fn the_log_says_how_each_request_ended_and_why_refusals_happened() {
    let count = Arc::new(AtomicU32::new(0));
    let controls = Controls::new(echo(count)).deny(Rule::new().kind(Kind::Object));
    let _ = get(&controls, "https://a.example/a.css", Kind::Style);
    let _ = get(&controls, "https://a.example/movie", Kind::Object);
    let log = controls.log();
    assert_eq!(log.len(), 2);
    assert_eq!(log[0].url, "https://a.example/a.css");
    assert_eq!(log[0].outcome, Outcome::Loaded { status: 200, bytes: 23, from_cache: false });
    match &log[1].outcome {
        Outcome::Failed(error) => {
            assert_eq!(error.kind, ErrorKind::Refused);
            assert!(error.message.contains("kind object"), "{}", error.message);
        }
        other => panic!("{other:?}"),
    }
}

#[test]
fn headers_and_user_agent_are_added_to_requests_that_do_not_set_them() {
    let seen = Arc::new(Mutex::new(Vec::new()));
    let sink = seen.clone();
    let controls = Controls::new(hook::from_fn(move |request: &Request| {
        sink.lock().unwrap().push(request.headers.clone());
        Ok(Response::ok("text/plain", ""))
    }))
    .user_agent("Margen test")
    .header("Accept-Language", "en");
    let mut request = Request::get("https://a.example/", Kind::Style);
    request.set_header("accept-language", "fr");
    hook::load_blocking(&controls, request).unwrap();
    let headers = seen.lock().unwrap()[0].clone();
    assert!(headers.contains(&("User-Agent".into(), "Margen test".into())));
    assert!(headers.contains(&("accept-language".into(), "fr".into())));
    assert!(!headers.iter().any(|(_, v)| v == "en"));
}
