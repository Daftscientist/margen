// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! A response cache that windows can share.

use alloc::collections::BTreeMap;
use alloc::string::String;
use alloc::sync::Arc;

use margen_platform::Mutex;

use crate::request::{Request, Response};

/// Successful responses kept by URL, shared by every [`crate::Controls`] given a clone of the same cache: a second
/// window that asks for the same style sheet or font gets it without a second load.
///
/// It keeps `GET` responses with a 2xx status, except those marked `Cache-Control: no-store`, for as long as the
/// cache lives: it is meant for one batch of pages, not as a browser's HTTP cache (no expiry, no revalidation). A
/// size limit drops the oldest responses first.
#[derive(Clone)]
pub struct Cache {
    inner: Arc<Mutex<Store>>,
}

impl Default for Cache {
    fn default() -> Cache {
        Cache { inner: Arc::new(Mutex::new(Store::default())) }
    }
}

#[derive(Default)]
struct Store {
    entries: BTreeMap<String, (u64, Response)>,
    next: u64,
    bytes: u64,
    max_bytes: Option<u64>,
}

impl Cache {
    /// An empty cache with no size limit.
    pub fn new() -> Cache {
        Cache::default()
    }

    /// An empty cache holding at most `max_bytes` of response bodies.
    pub fn with_limit(max_bytes: u64) -> Cache {
        let cache = Cache::default();
        cache.inner.lock().max_bytes = Some(max_bytes);
        cache
    }

    /// The response kept for `request`, if any.
    pub fn get(&self, request: &Request) -> Option<Response> {
        self.inner.lock().entries.get(&request.key()).map(|(_, response)| response.clone())
    }

    /// Keeps `response` for `request` if it may be kept (see [`Cache`]). Returns whether it was kept.
    pub fn insert(&self, request: &Request, response: &Response) -> bool {
        if request.method != "GET" || !response.is_success() || response.header("Cache-Control").is_some_and(|value| value.split(',').any(|d| d.trim().eq_ignore_ascii_case("no-store"))) {
            return false;
        }
        let size = response.body.len() as u64;
        let mut store = self.inner.lock();
        if store.max_bytes.is_some_and(|max| size > max) {
            return false;
        }
        let order = store.next;
        store.next += 1;
        if let Some((_, old)) = store.entries.insert(request.key(), (order, response.clone())) {
            store.bytes -= old.body.len() as u64;
        }
        store.bytes += size;
        while let Some(max) = store.max_bytes {
            if store.bytes <= max {
                break;
            }
            let oldest = store.entries.iter().min_by_key(|(_, (order, _))| *order).map(|(key, _)| key.clone());
            let Some(oldest) = oldest else { break };
            if let Some((_, removed)) = store.entries.remove(&oldest) {
                store.bytes -= removed.body.len() as u64;
            }
        }
        true
    }

    /// How many responses are kept.
    pub fn len(&self) -> usize {
        self.inner.lock().entries.len()
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// The bytes of the kept bodies.
    pub fn bytes(&self) -> u64 {
        self.inner.lock().bytes
    }

    /// Forgets every response.
    pub fn clear(&self) {
        let mut store = self.inner.lock();
        store.entries.clear();
        store.bytes = 0;
    }
}
