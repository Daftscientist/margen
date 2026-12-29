// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The controls wrapper: rules, limits, a cache, record and replay, and a log, around any hook.

use alloc::boxed::Box;
use alloc::collections::VecDeque;
use alloc::format;
use alloc::string::String;
use alloc::sync::Arc;
use alloc::vec::Vec;
use core::time::Duration;

use margen_platform::Mutex;

use crate::address;
use crate::cache::Cache;
use crate::hook::{Hook, Pending, Reply};
use crate::log::{LogEntry, Outcome};
use crate::record::Recording;
use crate::request::{ErrorKind, LoadError, LoadResult, Request};
use crate::rules::Rule;
use crate::url;

/// Limits on what the pages behind one [`Controls`] may load. `None` is no limit.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Limits {
    /// Bytes in one response body.
    pub response_bytes: Option<u64>,
    /// Bytes in every response body together.
    pub total_bytes: Option<u64>,
    /// Requests (each redirect counts as one more).
    pub requests: Option<u64>,
    /// Redirects in a row for one load. The engine stops at 20 in any case, as browsers do.
    pub redirects: Option<u32>,
    /// Requests the hook is working on at once; more wait their turn.
    pub concurrent: Option<u32>,
    /// Time from asking the hook to its answer.
    pub request_timeout: Option<Duration>,
    /// Time from the first request on ([`Controls::restart_page_clock`] starts it again): after it, unanswered requests end with a timeout and new ones are refused.
    pub page_timeout: Option<Duration>,
}

/// Wraps a hook in rules and limits. The same wrapper serves any hook, a ready-made adapter or the host's own.
///
/// In the order it applies them: the page time limit; the request count and redirect limits; the deny rules (any
/// match refuses), then the allow rules (when there are any, one must match); private and local addresses
/// (refused unless [`Controls::allow_private_addresses`]); the cache; the concurrency limit; then the hook, whose
/// answer is held to the time and byte limits, kept in the cache, added to a recording, and logged. Every request is
/// logged with how it ended and, when refused, why.
///
/// ```
/// use loader::{hook, Controls, ErrorKind, Kind, Request, Response, Rule};
/// let site = hook::from_fn(|_: &Request| Ok(Response::ok("text/css", "p { color: green }")));
/// let controls = Controls::new(site).deny(Rule::new().host("*.ads.example"));
/// assert!(hook::load_blocking(&controls, Request::get("https://example.com/a.css", Kind::Style)).is_ok());
/// let refused = hook::load_blocking(&controls, Request::get("https://x.ads.example/b.css", Kind::Style)).unwrap_err();
/// assert_eq!(refused.kind, ErrorKind::Refused);
/// let refused = hook::load_blocking(&controls, Request::get("http://127.0.0.1/c.css", Kind::Style)).unwrap_err();
/// assert_eq!(refused.kind, ErrorKind::Refused);
/// assert_eq!(controls.log().len(), 3);
/// ```
pub struct Controls {
    inner: Box<dyn Hook>,
    allow: Vec<Rule>,
    deny: Vec<Rule>,
    allow_private: bool,
    limits: Limits,
    cache: Option<Cache>,
    recording: Option<Recording>,
    headers: Vec<(String, String)>,
    clock: Arc<dyn Fn() -> u64 + Send + Sync>,
    state: Mutex<State>,
}

#[derive(Default)]
struct State {
    started_at: Option<u64>,
    requests: u64,
    bytes: u64,
    in_flight: Vec<InFlight>,
    waiting: VecDeque<(Request, Reply)>,
    log: Vec<LogEntry>,
}

struct InFlight {
    request: Request,
    reply: Reply,
    pending: Pending,
    deadline: Option<u64>,
}

impl Limits {
    /// The limits a window's `Load` engine applies unless the program sets others: 32 MiB per response, 256 MiB in all,
    /// 2,000 requests, 20 redirects in a row, 30 seconds for each request and 2 minutes for the page. They are far above
    /// what ordinary pages need, and end a page or a hook that would otherwise never finish.
    pub const fn safe_defaults() -> Limits {
        Limits {
            response_bytes: Some(32 << 20),
            total_bytes: Some(256 << 20),
            requests: Some(2000),
            redirects: Some(crate::MAX_REDIRECTS),
            concurrent: None,
            request_timeout: Some(Duration::from_secs(30)),
            page_timeout: Some(Duration::from_secs(120)),
        }
    }
}

impl Controls {
    /// Controls around `inner` with no rules and no limits, refusing private and local addresses.
    pub fn new(inner: impl Hook + 'static) -> Controls {
        Controls {
            inner: Box::new(inner),
            allow: Vec::new(),
            deny: Vec::new(),
            allow_private: false,
            limits: Limits::default(),
            cache: None,
            recording: None,
            headers: Vec::new(),
            clock: Arc::new(margen_platform::time::monotonic_nanos),
            state: Mutex::new(State::default()),
        }
    }

    /// Adds an allow rule. Once there is one, a request must match an allow rule to be made.
    pub fn allow(mut self, rule: Rule) -> Controls {
        self.allow.push(rule);
        self
    }

    /// Adds a deny rule: a request that matches it is refused, whatever the allow rules say.
    pub fn deny(mut self, rule: Rule) -> Controls {
        self.deny.push(rule);
        self
    }

    /// Lets requests reach private and local addresses (loopback, private networks, link-local, cloud metadata),
    /// which are refused by default. For a hook that serves only local content, such as files.
    pub fn allow_private_addresses(mut self, allow: bool) -> Controls {
        self.allow_private = allow;
        self
    }

    pub fn limits(mut self, limits: Limits) -> Controls {
        self.limits = limits;
        self
    }

    /// The limits set so far.
    pub fn current_limits(&self) -> Limits {
        self.limits
    }

    /// Answers from `cache` when it has the response, and keeps new responses in it.
    pub fn cache(mut self, cache: &Cache) -> Controls {
        self.cache = Some(cache.clone());
        self
    }

    /// Adds every answer of the hook to `recording`.
    pub fn record(mut self, recording: &Recording) -> Controls {
        self.recording = Some(recording.clone());
        self
    }

    /// Sets the `User-Agent` header of every request.
    pub fn user_agent(self, user_agent: &str) -> Controls {
        self.header("User-Agent", user_agent)
    }

    /// Sets header `name` on every request that does not set it already.
    pub fn header(mut self, name: &str, value: &str) -> Controls {
        crate::request::set_header(&mut self.headers, name, value);
        self
    }

    /// Reads time from `clock` (nanoseconds, any fixed origin) instead of the platform's monotonic clock: for tests.
    pub fn clock(mut self, clock: impl Fn() -> u64 + Send + Sync + 'static) -> Controls {
        self.clock = Arc::new(clock);
        self
    }

    /// Starts the page's time limit again: it counts from the next request on. A window calls it each time its page has
    /// finished loading, so that an image added an hour later has the whole limit too.
    pub fn restart_page_clock(&self) {
        self.state.lock().started_at = None;
    }

    /// Every request so far, in the order they were made, with how each ended. Requests still waiting for an answer
    /// are not in it yet.
    pub fn log(&self) -> Vec<LogEntry> {
        self.state.lock().log.clone()
    }

    /// Requests made so far (including refused ones).
    pub fn request_count(&self) -> u64 {
        self.state.lock().requests
    }

    /// Bytes of response bodies received from the hook so far.
    pub fn byte_count(&self) -> u64 {
        self.state.lock().bytes
    }

    fn finish(&self, request: &Request, reply: Reply, result: LoadResult, from_cache: bool) {
        let outcome = match &result {
            Ok(response) => Outcome::Loaded { status: response.status, bytes: response.body.len() as u64, from_cache },
            Err(error) => Outcome::Failed(error.clone()),
        };
        self.state.lock().log.push(LogEntry { url: request.url.clone(), kind: request.kind, outcome });
        reply.send(result);
    }

    /// The reason to refuse `request` before it reaches the hook, if any.
    fn refusal(&self, request: &Request, now: u64) -> Option<LoadError> {
        let state = self.state.lock();
        if let (Some(limit), Some(started)) = (self.limits.page_timeout, state.started_at) {
            if now.saturating_sub(started) >= nanos(limit) {
                return Some(LoadError::new(ErrorKind::Timeout, format!("the page's time limit of {} ms has passed", limit.as_millis())));
            }
        }
        if let Some(limit) = self.limits.requests {
            if state.requests > limit {
                return Some(LoadError::new(ErrorKind::LimitExceeded, format!("the limit of {limit} requests is reached")));
            }
        }
        if let Some(limit) = self.limits.redirects {
            if request.redirects > limit {
                return Some(LoadError::new(ErrorKind::LimitExceeded, format!("the limit of {limit} redirects is reached")));
            }
        }
        if let Some(index) = self.deny.iter().position(|rule| rule.matches(request)) {
            return Some(LoadError::new(ErrorKind::Refused, format!("deny rule {} ({}) matches {}", index + 1, describe(&self.deny[index]), request.url)));
        }
        if !self.allow.is_empty() && !self.allow.iter().any(|rule| rule.matches(request)) {
            return Some(LoadError::new(ErrorKind::Refused, format!("no allow rule matches {} ({} request)", request.url, request.kind)));
        }
        if !self.allow_private {
            if let Some(parts) = url::split(&request.url) {
                if let Some(reason) = address::private_host_reason(parts.host) {
                    return Some(LoadError::new(ErrorKind::Refused, format!("{} is {}; private and local addresses are refused unless allowed", parts.host, reason)));
                }
            }
        }
        None
    }

    fn begin(&self, mut request: Request, reply: Reply, now: u64) {
        for (name, value) in &self.headers {
            if request.header(name).is_none() {
                request.headers.push((name.clone(), value.clone()));
            }
        }
        let (inner_reply, pending) = reply.linked();
        let deadline = self.limits.request_timeout.map(|limit| now.saturating_add(nanos(limit)));
        self.state.lock().in_flight.push(InFlight { request: request.clone(), reply, pending, deadline });
        self.inner.load(request, inner_reply);
    }

    /// Takes the answers that arrived and the requests whose time ran out, and starts waiting requests while there
    /// is room. Returns whether anything moved on.
    fn settle(&self) -> bool {
        let now = (self.clock)();
        let page_deadline = self.page_deadline();
        let mut done = Vec::new();
        {
            let mut state = self.state.lock();
            let mut index = 0;
            while index < state.in_flight.len() {
                let flight = &state.in_flight[index];
                if let Some(result) = flight.pending.take() {
                    done.push((state.in_flight.remove(index), Some(result)));
                } else if flight.deadline.is_some_and(|d| now >= d) || page_deadline.is_some_and(|d| now >= d) {
                    done.push((state.in_flight.remove(index), None));
                } else {
                    index += 1;
                }
            }
        }
        let progressed = !done.is_empty();
        for (flight, result) in done {
            let result = match result {
                Some(result) => self.check_answer(&flight.request, result),
                None => {
                    let limit = if flight.deadline.is_some_and(|d| now >= d) { self.limits.request_timeout } else { self.limits.page_timeout };
                    let which = if flight.deadline.is_some_and(|d| now >= d) { "request's" } else { "page's" };
                    Err(LoadError::new(ErrorKind::Timeout, format!("the {which} time limit of {} ms passed before {} was answered", limit.unwrap_or_default().as_millis(), flight.request.url)))
                }
            };
            self.finish(&flight.request, flight.reply, result, false);
        }
        let started = self.start_waiting(now);
        progressed || started
    }

    /// Holds an answer from the hook to the byte limits, and keeps it in the cache and the recording.
    fn check_answer(&self, request: &Request, result: LoadResult) -> LoadResult {
        if let Some(recording) = &self.recording {
            recording.insert(request, result.clone());
        }
        let response = result?;
        let size = response.body.len() as u64;
        {
            let mut state = self.state.lock();
            if let Some(limit) = self.limits.response_bytes {
                if size > limit {
                    return Err(LoadError::new(ErrorKind::LimitExceeded, format!("{} is {size} bytes, over the limit of {limit} bytes per response", request.url)));
                }
            }
            if let Some(limit) = self.limits.total_bytes {
                if state.bytes + size > limit {
                    return Err(LoadError::new(ErrorKind::LimitExceeded, format!("{} would bring the total to {} bytes, over the limit of {limit}", request.url, state.bytes + size)));
                }
            }
            state.bytes += size;
        }
        if let Some(cache) = &self.cache {
            cache.insert(request, &response);
        }
        Ok(response)
    }

    fn start_waiting(&self, now: u64) -> bool {
        let mut started = false;
        loop {
            let next = {
                let mut state = self.state.lock();
                let room = self.limits.concurrent.is_none_or(|limit| state.in_flight.len() < limit as usize);
                if !room {
                    None
                } else {
                    state.waiting.pop_front()
                }
            };
            let Some((request, reply)) = next else { return started };
            started = true;
            self.begin(request, reply, now);
        }
    }

    fn page_deadline(&self) -> Option<u64> {
        let started = self.state.lock().started_at?;
        Some(started.saturating_add(nanos(self.limits.page_timeout?)))
    }
}

impl Hook for Controls {
    fn load(&self, request: Request, reply: Reply) {
        let now = (self.clock)();
        {
            let mut state = self.state.lock();
            state.started_at.get_or_insert(now);
            state.requests += 1;
        }
        if let Some(error) = self.refusal(&request, now) {
            return self.finish(&request, reply, Err(error), false);
        }
        if let Some(response) = self.cache.as_ref().and_then(|cache| cache.get(&request)) {
            return self.finish(&request, reply, Ok(response), true);
        }
        self.state.lock().waiting.push_back((request, reply));
        self.start_waiting(now);
        // A hook that answered at once is settled at once.
        self.settle();
    }

    fn poll(&self) -> bool {
        let inner = self.inner.poll();
        self.settle() || inner
    }

    fn next_deadline(&self) -> Option<u64> {
        let state = self.state.lock();
        let own = state.in_flight.iter().filter_map(|flight| flight.deadline).min();
        drop(state);
        [own, self.page_deadline().filter(|_| !self.state.lock().in_flight.is_empty()), self.inner.next_deadline()].into_iter().flatten().min()
    }
}

fn nanos(duration: Duration) -> u64 {
    u64::try_from(duration.as_nanos()).unwrap_or(u64::MAX)
}

fn describe(rule: &Rule) -> String {
    let mut parts = Vec::new();
    if let Some(scheme) = &rule.scheme {
        parts.push(format!("scheme {scheme}"));
    }
    if let Some(host) = &rule.host {
        parts.push(format!("host {host}"));
    }
    if let Some(url) = &rule.url {
        parts.push(format!("URL {url}"));
    }
    if let Some(kind) = rule.kind {
        parts.push(format!("kind {kind}"));
    }
    if parts.is_empty() {
        return String::from("every request");
    }
    parts.join(", ")
}
