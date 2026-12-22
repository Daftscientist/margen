// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The files hook serves what is inside its root and nothing else.

use std::fs;
use std::path::PathBuf;

use load_files::Files;
use loader::{hook, ErrorKind, Kind, Request};

fn site() -> PathBuf {
    let dir = std::env::temp_dir().join(format!("load-files-test-{}-{}", std::process::id(), std::thread::current().name().unwrap_or("t").replace("::", "-")));
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(dir.join("public/css")).unwrap();
    fs::write(dir.join("public/css/a b.css"), "p { color: green }").unwrap();
    fs::write(dir.join("public/font.woff2"), [0u8, 1, 2]).unwrap();
    fs::write(dir.join("secret.txt"), "do not serve").unwrap();
    dir
}

#[test]
fn serves_file_urls_inside_the_root() {
    let dir = site();
    let root = fs::canonicalize(dir.join("public")).unwrap();
    let files = Files::new(&root).unwrap();
    let url = format!("file://{}/css/a%20b.css", root.display());
    let response = hook::load_blocking(&files, Request::get(&url, Kind::Style)).unwrap();
    assert_eq!(response.body, b"p { color: green }");
    assert_eq!(response.content_type(), Some("text/css"));
    let font = hook::load_blocking(&files, Request::get(format!("file://localhost{}/font.woff2", root.display()), Kind::Font)).unwrap();
    assert_eq!(font.content_type(), Some("font/woff2"));
}

#[test]
fn refuses_what_lies_outside_the_root() {
    let dir = site();
    let root = fs::canonicalize(dir.join("public")).unwrap();
    let files = Files::new(&root).unwrap();
    for url in [
        format!("file://{}/secret.txt", dir.display()),
        format!("file://{}/../secret.txt", root.display()),
        format!("file://{}/%2e%2e/secret.txt", root.display()),
        "file:///etc/passwd".to_string(),
        "file://otherhost/share/x.css".to_string(),
        "https://example.com/a.css".to_string(),
    ] {
        let error = hook::load_blocking(&files, Request::get(&url, Kind::Style)).unwrap_err();
        assert_eq!(error.kind, ErrorKind::Refused, "{url}: {}", error.message);
    }
    #[cfg(unix)]
    {
        std::os::unix::fs::symlink(dir.join("secret.txt"), root.join("link.txt")).unwrap();
        let error = hook::load_blocking(&files, Request::get(format!("file://{}/link.txt", root.display()), Kind::Other)).unwrap_err();
        assert_eq!(error.kind, ErrorKind::Refused, "{}", error.message);
    }
}

#[test]
fn serves_a_url_prefix_from_the_root() {
    let dir = site();
    let files = Files::at("https://example.com/", dir.join("public")).unwrap();
    let response = hook::load_blocking(&files, Request::get("https://example.com/css/a%20b.css?v=2#x", Kind::Style)).unwrap();
    assert_eq!(response.body, b"p { color: green }");
    let missing = hook::load_blocking(&files, Request::get("https://example.com/css/none.css", Kind::Style)).unwrap_err();
    assert_eq!(missing.kind, ErrorKind::NotFound);
    let outside = hook::load_blocking(&files, Request::get("https://example.com/../secret.txt", Kind::Style)).unwrap_err();
    assert_eq!(outside.kind, ErrorKind::Refused);
    let other = hook::load_blocking(&files, Request::get("https://example.org/css/a%20b.css", Kind::Style)).unwrap_err();
    assert_eq!(other.kind, ErrorKind::Refused);
}

#[test]
fn a_root_that_is_not_a_directory_is_an_error() {
    let dir = site();
    assert!(Files::new(dir.join("secret.txt")).is_err());
    assert!(Files::new(dir.join("missing")).is_err());
}
