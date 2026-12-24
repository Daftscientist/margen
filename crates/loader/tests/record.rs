// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Record and replay: a recording made through the controls answers the same requests the same way, with no hook,
//! after a round trip through bytes.

use std::sync::atomic::{AtomicU32, Ordering::SeqCst};
use std::sync::Arc;

use loader::{hook, Controls, ErrorKind, Kind, Recording, Request, Response};

#[test]
fn record_then_replay_gives_the_same_answers() {
    let count = Arc::new(AtomicU32::new(0));
    let counter = count.clone();
    let site = hook::from_fn(move |request: &Request| {
        counter.fetch_add(1, SeqCst);
        match request.url.as_str() {
            "https://a.example/style.css" => {
                let mut response = Response::ok("text/css; charset=utf-8", "@import url(more.css); p { color: red }");
                response.set_header("Access-Control-Allow-Origin", "*");
                Ok(response)
            }
            "https://a.example/font.woff2" => Ok(Response::ok("font/woff2", vec![0u8, 1, 2, 255])),
            "https://a.example/gone.png" => Ok(Response::with_status(404, "")),
            _ => Err(loader::LoadError::new(ErrorKind::Network, "connection reset")),
        }
    });
    let recording = Recording::new();
    let controls = Controls::new(site).record(&recording);
    let urls = ["https://a.example/style.css", "https://a.example/font.woff2", "https://a.example/gone.png", "https://a.example/broken"];
    let first: Vec<_> = urls.iter().map(|url| hook::load_blocking(&controls, Request::get(*url, Kind::Other))).collect();
    assert_eq!(count.load(SeqCst), 4);
    assert_eq!(recording.len(), 4);

    let bytes = recording.to_bytes();
    let restored = Recording::from_bytes(&bytes).unwrap();
    assert_eq!(restored.to_bytes(), bytes, "the format reads back to the same bytes");
    let replay = restored.replay();
    let second: Vec<_> = urls.iter().map(|url| hook::load_blocking(&replay, Request::get(*url, Kind::Other))).collect();
    assert_eq!(first, second);
    assert_eq!(count.load(SeqCst), 4, "replay never reaches the site");

    let missing = hook::load_blocking(&replay, Request::get("https://a.example/new.css", Kind::Style)).unwrap_err();
    assert_eq!(missing.kind, ErrorKind::NotFound);
}

#[test]
fn damaged_recordings_are_refused_with_a_reason() {
    let recording = Recording::new();
    recording.insert(&Request::get("https://a.example/", Kind::Style), Ok(Response::ok("text/css", "p{}")));
    let bytes = recording.to_bytes();
    for cut in [0, 4, 8, bytes.len() - 1] {
        let error = Recording::from_bytes(&bytes[..cut]).err().expect("a cut recording is refused");
        assert!(error.message.contains("cannot be read"), "{}", error.message);
    }
    let mut extra = bytes.clone();
    extra.push(0);
    assert!(Recording::from_bytes(&extra).is_err());
}
