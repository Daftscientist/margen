// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Margen's loader: how a page gets its style sheets, fonts, images and other subresources.
//!
//! The engine decides what a page needs (WebKit's own loader code: `<link rel=stylesheet>`, `@import`,
//! `@font-face`, images, `<object>` data, SVG references), builds each request (the URL resolved against the
//! document's base URL, the [`Kind`], the headers), checks it against the page's Content-Security-Policy, checks the
//! response against CORS, and applies it as a browser does. It never opens a socket or a file. The bytes come from
//! the host, through one [`Hook`]: `load(request) -> response`, answered at once or later.
//!
//! - [`Load`] is the engine a window is to be given (`Load(hook, cors=True, csp=True)`). Without it, nothing loads
//!   but `data:` URLs and inline style. The engine side, `shim/HostResourceRequester` (feature `engine`), is the
//!   document's requester that does the CSP and CORS checks and applies the answers; attaching it to a `Window`
//!   document is the `margen` crate's part and is not done yet (docs/LOADING.md, "What works today").
//! - [`hook`] has the ways to make a hook: [`hook::from_fn`] (answers at once), [`hook::from_future`] (an `async`
//!   function), or any type that implements [`Hook`] and answers through the [`Reply`] when it likes.
//! - [`Controls`] wraps any hook in allow and deny [`Rule`]s, private-address blocking (on by default), [`Limits`],
//!   a shared [`Cache`], recording into a [`Recording`] (whose [`Recording::replay`] is a hook again) and a log.
//! - Ready-made hooks are separate crates: `load-files` serves files under one directory. An HTTP client is not
//!   part of Margen; a host passes its own.
//!
//! ```
//! use loader::{hook, Controls, Kind, Limits, Request, Response, Rule};
//!
//! let site = hook::from_fn(|request: &Request| match request.url.as_str() {
//!     "https://example.com/style.css" => Ok(Response::ok("text/css", "h1 { color: green }")),
//!     _ => Ok(Response::with_status(404, "")),
//! });
//! let controls = Controls::new(site)
//!     .allow(Rule::new().host("example.com"))
//!     .limits(Limits { requests: Some(100), ..Limits::default() });
//! let answer = hook::load_blocking(&controls, Request::get("https://example.com/style.css", Kind::Style)).unwrap();
//! assert_eq!(answer.body, b"h1 { color: green }");
//! assert!(hook::load_blocking(&controls, Request::get("https://other.example/x.css", Kind::Style)).is_err());
//! ```
//!
//! # Threads
//!
//! Hooks, controls, caches and recordings belong to the document thread (they are not `Send`). A [`Reply`] may be
//! sent to any thread and answered there; the answer is applied on the document thread at the next poll.

#![no_std]
#![deny(unsafe_op_in_unsafe_fn)]

extern crate alloc;

// The engine side's C++ (shim/) uses CachedFont, whose code the cssstyle crate compiles; no Rust here names it, so it
// is linked by name.
#[cfg(feature = "engine")]
use cssstyle as _;

pub mod address;
mod cache;
mod ffi;
mod controls;
pub mod hook;
mod loader;
mod log;
mod record;
mod request;
mod rules;
pub mod url;

pub use cache::Cache;
pub use controls::{Controls, Limits};
pub use hook::{Hook, Pending, Reply, Signal};
pub use loader::{Load, Loaded, Loader};
pub use log::{LogEntry, Outcome};
pub use record::{Recording, Replay};
pub use request::{reason_phrase, ErrorKind, Kind, LoadError, LoadResult, Mode, Request, Response};
pub use rules::Rule;

/// The most redirects the engine follows for one load, as browsers do (Fetch, "HTTP-redirect fetch").
pub const MAX_REDIRECTS: u32 = 20;
