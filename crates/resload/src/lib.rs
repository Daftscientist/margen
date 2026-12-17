//! WebKit's resource loading values: requests and responses with their header maps and HTTP cache rules, form data
//! encoding, Subresource Integrity metadata and digests, `data:` URLs, `Content-Range` values, and the memory cache with the
//! cached resources it holds.
//!
//! Every answer comes from the engine's own C++ (`ResourceRequest`, `ResourceResponse`, `FormData`, `CacheValidation`,
//! `SubresourceIntegrity`, `DataURLDecoder`, `CachedRawResource`, `CachedImage`, `MemoryCache`), so it is the answer
//! WebKit gives when it loads a page. Nothing here touches the network: requests and responses are values, and a cached
//! resource is filled by the caller. Nothing here decodes images either: a cached image keeps its bytes, and the drawable
//! image they become comes from an image layer above this crate.
//!
//! ```
//! use resload::{FormData, FormEncoding, FormEntry, Request, Response};
//! let mut request = Request::new("https://example.com/search");
//! request.set_method("POST");
//! let body = FormData::encode(&[FormEntry::text("q", "a b&c")], "UTF-8", FormEncoding::UrlEncoded);
//! request.set_body(Some(&body));
//! assert_eq!(request.body().unwrap(), b"q=a+b%26c");
//!
//! let mut response = Response::new("https://example.com/search", "text/html", None, Some("utf-8"));
//! response.set_status(200, "OK");
//! response.set_header("Cache-Control", "max-age=60, must-revalidate");
//! assert_eq!(response.max_age(), Some(60.0));
//! ```

use std::os::raw::c_char;
use std::path::{Path, PathBuf};
use std::sync::mpsc;
use std::sync::{Mutex, OnceLock};

// The native code needs WTF and the WebCore base; make sure their static library is part of the link.
extern crate margen_wtf;

#[repr(C)]
struct NativeFormEntry {
    name: *const c_char,
    name_len: usize,
    value: *const c_char,
    value_len: usize,
    is_file: bool,
    content_type: *const c_char,
    content_type_len: usize,
    path: *const c_char,
    path_len: usize,
}

extern "C" {
    fn margen_resload_initialize();
    fn margen_resload_free(pointer: *mut std::ffi::c_void);

    fn margen_resload_request_new(url: *const c_char, len: usize) -> usize;
    fn margen_resload_request_free(request: usize);
    fn margen_resload_request_get(request: usize, part: u32, len: *mut usize) -> *mut c_char;
    fn margen_resload_request_set(request: usize, part: u32, value: *const c_char, len: usize);
    fn margen_resload_request_header(request: usize, name: *const c_char, name_len: usize, present: *mut bool, len: *mut usize) -> *mut c_char;
    fn margen_resload_request_change_header(request: usize, mode: u32, name: *const c_char, name_len: usize, value: *const c_char, value_len: usize);
    fn margen_resload_request_headers(request: usize, len: *mut usize) -> *mut c_char;
    fn margen_resload_request_cache_policy(request: usize) -> u8;
    fn margen_resload_request_set_cache_policy(request: usize, policy: u8);
    fn margen_resload_request_is_conditional(request: usize) -> bool;
    fn margen_resload_request_make_unconditional(request: usize);
    fn margen_resload_request_equal(a: usize, b: usize) -> bool;
    fn margen_resload_request_set_body(request: usize, body: usize);
    fn margen_resload_request_body(request: usize, present: *mut bool, len: *mut usize) -> *mut u8;
    fn margen_resload_request_redirected(request: usize, response: usize, clear_referrer_on_https_to_http: bool) -> usize;

    fn margen_resload_response_new(
        url: *const c_char,
        url_len: usize,
        mime_type: *const c_char,
        mime_type_len: usize,
        expected_length: i64,
        encoding: *const c_char,
        encoding_len: usize,
    ) -> usize;
    fn margen_resload_response_free(response: usize);
    fn margen_resload_response_set_status(response: usize, code: i32, text: *const c_char, len: usize);
    fn margen_resload_response_status(response: usize) -> i32;
    fn margen_resload_response_get(response: usize, part: u32, len: *mut usize) -> *mut c_char;
    fn margen_resload_response_expected_content_length(response: usize) -> i64;
    fn margen_resload_response_header(response: usize, name: *const c_char, name_len: usize, present: *mut bool, len: *mut usize) -> *mut c_char;
    fn margen_resload_response_change_header(response: usize, mode: u32, name: *const c_char, name_len: usize, value: *const c_char, value_len: usize);
    fn margen_resload_response_headers(response: usize, len: *mut usize) -> *mut c_char;
    fn margen_resload_response_flag(response: usize, flag: u32) -> bool;
    fn margen_resload_response_max_age(response: usize, present: *mut bool) -> f64;
    fn margen_resload_response_freshness_lifetime(response: usize, received_at: f64) -> f64;
    fn margen_resload_varying_request_headers(request: usize, response: usize, reusable: *mut bool, len: *mut usize) -> *mut c_char;
    fn margen_resload_varying_request_headers_match(original: usize, response: usize, request: usize) -> bool;
    fn margen_resload_sanitize_suggested_filename(name: *const c_char, name_len: usize, len: *mut usize) -> *mut c_char;

    fn margen_resload_form_data_encode(entries: *const NativeFormEntry, count: usize, encoding: *const c_char, encoding_len: usize, kind: u32) -> usize;
    fn margen_resload_form_data_from_bytes(bytes: *const u8, len: usize) -> usize;
    fn margen_resload_form_data_release(form_data: usize);
    fn margen_resload_form_data_flatten(form_data: usize, len: *mut usize) -> *mut u8;
    fn margen_resload_form_data_boundary(form_data: usize, len: *mut usize) -> *mut c_char;
    fn margen_resload_form_data_length(form_data: usize) -> u64;

    fn margen_resload_parse_integrity(metadata: *const c_char, len: usize, none: *mut bool, out_len: *mut usize) -> *mut c_char;
    fn margen_resload_digest(algorithm: u32, bytes: *const u8, len: usize, out_len: *mut usize) -> *mut u8;
    fn margen_resload_resource_matches_integrity(resource: usize, metadata: *const c_char, len: usize) -> bool;
    fn margen_resload_decode_data_url(url: *const c_char, len: usize, media_type: *mut *mut c_char, media_type_len: *mut usize, out_len: *mut usize) -> *mut u8;
    fn margen_resload_parse_content_range(value: *const c_char, len: usize, first: *mut i64, last: *mut i64, instance_length: *mut i64) -> bool;

    fn margen_resload_resource_new(request: usize, document_origin: *const c_char, len: usize) -> usize;
    fn margen_resload_resource_release(resource: usize);
    fn margen_resload_resource_finish(resource: usize, response: usize, body: *const u8, len: usize);
    fn margen_resload_resource_get(resource: usize, part: u32, len: *mut usize) -> *mut c_char;
    fn margen_resload_resource_body(resource: usize, present: *mut bool, len: *mut usize) -> *mut u8;
    fn margen_resload_resource_size(resource: usize, what: u32) -> u64;
    fn margen_resload_resource_flag(resource: usize, flag: u32) -> bool;
    fn margen_resload_image_new(request: usize, document_origin: *const c_char, len: usize) -> usize;
    fn margen_resload_image_size(resource: usize, what: u32, factor: f32, width: *mut f32, height: *mut f32) -> bool;
    fn margen_resload_image_flag(resource: usize, flag: u32) -> bool;
    fn margen_resload_image_client_new() -> usize;
    fn margen_resload_image_client_release(client: usize);
    fn margen_resload_image_client_attach(resource: usize, client: usize, attach: bool) -> bool;
    fn margen_resload_image_client_count(client: usize, what: u32) -> u64;
    fn margen_resload_client_new() -> usize;
    fn margen_resload_client_release(client: usize);
    fn margen_resload_client_attach(resource: usize, client: usize, attach: bool);
    fn margen_resload_client_count(client: usize, what: u32) -> u64;
    fn margen_resload_cache_add(resource: usize) -> bool;
    fn margen_resload_cache_remove(resource: usize);
    fn margen_resload_cache_lookup(request: usize) -> usize;
    fn margen_resload_cache_size() -> u64;
    fn margen_resload_cache_set_capacities(min_dead: u32, max_dead: u32, total: u32);
    fn margen_resload_cache_prune(what: u32, bytes: u32);
}

/// Text for the shim: a pointer and a length. The shim copies what it keeps.
fn text(s: &str) -> (*const c_char, usize) {
    (s.as_ptr().cast(), s.len())
}

/// Takes a malloc'ed buffer of `len` bytes from the shim.
///
/// # Safety
/// `ptr` must come from the shim (or be null) and hold `len` bytes.
unsafe fn take_bytes(ptr: *mut u8, len: usize) -> Vec<u8> {
    if ptr.is_null() {
        return Vec::new();
    }
    let out = std::slice::from_raw_parts(ptr, len).to_vec();
    margen_resload_free(ptr.cast());
    out
}

/// # Safety
/// As for [`take_bytes`].
unsafe fn take_string(ptr: *mut c_char, len: usize) -> String {
    String::from_utf8_lossy(&take_bytes(ptr.cast(), len)).into_owned()
}

/// Splits "a\0b\0c\0d\0" into strings.
fn split_nul(bytes: &[u8]) -> Vec<String> {
    let mut parts: Vec<String> = bytes.split(|&b| b == 0).map(|part| String::from_utf8_lossy(part).into_owned()).collect();
    // The list ends with a NUL, which leaves an empty last part.
    parts.pop();
    parts
}

fn pairs(bytes: &[u8]) -> Vec<(String, String)> {
    let parts = split_nul(bytes);
    parts.chunks(2).filter(|pair| pair.len() == 2).map(|pair| (pair[0].clone(), pair[1].clone())).collect()
}

type Job = Box<dyn FnOnce() + Send>;

/// The engine's strings are not shared between threads and the memory cache belongs to the main thread, so every call
/// runs on one engine thread that the crate starts on first use. Calls from any thread are serialized onto it.
fn on_engine_thread<T: Send + 'static>(job: impl FnOnce() -> T + Send + 'static) -> T {
    static ENGINE: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    let sender = ENGINE.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<Job>();
        std::thread::Builder::new()
            .name("resload engine".into())
            .spawn(move || {
                unsafe { margen_resload_initialize() };
                for job in rx {
                    job();
                }
            })
            .expect("spawn the resload engine thread");
        Mutex::new(tx)
    });
    let (done_tx, done_rx) = mpsc::channel();
    sender
        .lock()
        .expect("the resload engine thread is running")
        .send(Box::new(move || {
            let _ = done_tx.send(job());
        }))
        .expect("the resload engine thread is running");
    done_rx.recv().expect("the resload engine thread answered")
}

/// Reads a string the shim returns for an engine object (`handle`) and a selector.
fn get_string(handle: usize, part: u32, getter: unsafe extern "C" fn(usize, u32, *mut usize) -> *mut c_char) -> String {
    on_engine_thread(move || {
        let mut len = 0;
        // SAFETY: `handle` is a live engine object of the getter's type; the shim returns a malloc'ed copy.
        unsafe { take_string(getter(handle, part, &mut len), len) }
    })
}

type HeaderGetter = unsafe extern "C" fn(usize, *const c_char, usize, *mut bool, *mut usize) -> *mut c_char;
type HeaderChanger = unsafe extern "C" fn(usize, u32, *const c_char, usize, *const c_char, usize);
type HeaderLister = unsafe extern "C" fn(usize, *mut usize) -> *mut c_char;

fn get_header(handle: usize, name: &str, getter: HeaderGetter) -> Option<String> {
    let name = name.to_owned();
    on_engine_thread(move || {
        let (mut present, mut len) = (false, 0);
        let (ptr, name_len) = text(&name);
        // SAFETY: as for get_string.
        let value = unsafe { take_string(getter(handle, ptr, name_len, &mut present, &mut len), len) };
        present.then_some(value)
    })
}

fn change_header(handle: usize, mode: u32, name: &str, value: &str, changer: HeaderChanger) {
    let (name, value) = (name.to_owned(), value.to_owned());
    on_engine_thread(move || {
        let ((name_ptr, name_len), (value_ptr, value_len)) = (text(&name), text(&value));
        // SAFETY: as for get_string.
        unsafe { changer(handle, mode, name_ptr, name_len, value_ptr, value_len) }
    })
}

fn list_headers(handle: usize, lister: HeaderLister) -> Vec<(String, String)> {
    on_engine_thread(move || {
        let mut len = 0;
        // SAFETY: as for get_string.
        pairs(&unsafe { take_bytes(lister(handle, &mut len).cast(), len) })
    })
}

/// How a request may use the HTTP cache (the engine's `ResourceRequestCachePolicy`, Fetch's cache modes).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum CachePolicy {
    /// Fetch `default`: use the cache by the HTTP rules.
    UseProtocolCachePolicy,
    /// Fetch `reload`: ignore cached data.
    ReloadIgnoringCacheData,
    /// Fetch `force-cache`: use cached data even when stale.
    ReturnCacheDataElseLoad,
    /// Fetch `only-if-cached`: use cached data only, even when stale.
    ReturnCacheDataDontLoad,
    /// Fetch `no-store`: bypass the cache entirely.
    DoNotUseAnyCache,
    /// Fetch `no-cache`: use cached data only after revalidating it.
    RefreshAnyCacheData,
}

impl CachePolicy {
    const ALL: [CachePolicy; 6] = [
        CachePolicy::UseProtocolCachePolicy,
        CachePolicy::ReloadIgnoringCacheData,
        CachePolicy::ReturnCacheDataElseLoad,
        CachePolicy::ReturnCacheDataDontLoad,
        CachePolicy::DoNotUseAnyCache,
        CachePolicy::RefreshAnyCacheData,
    ];
}

/// A request for a resource: URL, method, header map, body and cache policy (the engine's `ResourceRequest`).
#[derive(Debug)]
pub struct Request {
    handle: usize,
}

impl Request {
    /// A GET request for `url`, with the default cache policy and no headers.
    pub fn new(url: &str) -> Request {
        let url = url.to_owned();
        let handle = on_engine_thread(move || {
            let (ptr, len) = text(&url);
            // SAFETY: the shim copies the URL.
            unsafe { margen_resload_request_new(ptr, len) }
        });
        Request { handle }
    }

    fn set(&mut self, part: u32, value: &str) {
        let (handle, value) = (self.handle, value.to_owned());
        on_engine_thread(move || {
            let (ptr, len) = text(&value);
            // SAFETY: `handle` is this live request.
            unsafe { margen_resload_request_set(handle, part, ptr, len) }
        })
    }

    /// The request URL as the engine serializes it (empty when it is not a valid URL).
    pub fn url(&self) -> String {
        get_string(self.handle, 0, margen_resload_request_get)
    }
    pub fn set_url(&mut self, url: &str) {
        self.set(0, url)
    }
    pub fn method(&self) -> String {
        get_string(self.handle, 1, margen_resload_request_get)
    }
    pub fn set_method(&mut self, method: &str) {
        self.set(1, method)
    }
    /// The `Referer` header; empty when there is none.
    pub fn referrer(&self) -> String {
        get_string(self.handle, 2, margen_resload_request_get)
    }
    /// Sets the `Referer` header; an empty value removes it.
    pub fn set_referrer(&mut self, referrer: &str) {
        self.set(2, referrer)
    }
    /// The `Origin` header; empty when there is none.
    pub fn origin(&self) -> String {
        get_string(self.handle, 3, margen_resload_request_get)
    }
    /// Sets the `Origin` header; an empty value removes it.
    pub fn set_origin(&mut self, origin: &str) {
        self.set(3, origin)
    }
    /// The `Content-Type` header; empty when there is none.
    pub fn content_type(&self) -> String {
        get_string(self.handle, 4, margen_resload_request_get)
    }
    /// Sets the `Content-Type` header; an empty value removes it.
    pub fn set_content_type(&mut self, content_type: &str) {
        self.set(4, content_type)
    }
    pub fn user_agent(&self) -> String {
        get_string(self.handle, 5, margen_resload_request_get)
    }
    pub fn set_user_agent(&mut self, user_agent: &str) {
        self.set(5, user_agent)
    }
    /// The URL whose site decides which cookies are first-party.
    pub fn first_party_for_cookies(&self) -> String {
        get_string(self.handle, 6, margen_resload_request_get)
    }
    pub fn set_first_party_for_cookies(&mut self, url: &str) {
        self.set(6, url)
    }
    /// The partition the memory cache files the request under (empty when the request has none).
    pub fn cache_partition(&self) -> String {
        get_string(self.handle, 7, margen_resload_request_get)
    }

    /// The value of a header, whatever the case of `name`; `None` when the request has no such header.
    pub fn header(&self, name: &str) -> Option<String> {
        get_header(self.handle, name, margen_resload_request_header)
    }
    /// Sets a header, replacing any value it had.
    pub fn set_header(&mut self, name: &str, value: &str) {
        change_header(self.handle, 0, name, value, margen_resload_request_change_header)
    }
    /// Adds a value to a header: a header that already has one gets `", "` and the new value appended.
    pub fn add_header(&mut self, name: &str, value: &str) {
        change_header(self.handle, 1, name, value, margen_resload_request_change_header)
    }
    pub fn remove_header(&mut self, name: &str) {
        change_header(self.handle, 2, name, "", margen_resload_request_change_header)
    }
    /// Every header, as the engine's header map orders them (known header names first).
    pub fn headers(&self) -> Vec<(String, String)> {
        list_headers(self.handle, margen_resload_request_headers)
    }

    pub fn cache_policy(&self) -> CachePolicy {
        let handle = self.handle;
        // SAFETY: `handle` is this live request.
        let policy = on_engine_thread(move || unsafe { margen_resload_request_cache_policy(handle) });
        CachePolicy::ALL[policy as usize]
    }
    pub fn set_cache_policy(&mut self, policy: CachePolicy) {
        let handle = self.handle;
        // SAFETY: `handle` is this live request.
        on_engine_thread(move || unsafe { margen_resload_request_set_cache_policy(handle, policy as u8) })
    }
    /// Whether the request carries a cache validator (`If-Modified-Since`, `If-None-Match`, `If-Range`, ...).
    pub fn is_conditional(&self) -> bool {
        let handle = self.handle;
        // SAFETY: `handle` is this live request.
        on_engine_thread(move || unsafe { margen_resload_request_is_conditional(handle) })
    }
    /// Removes the cache validators.
    pub fn make_unconditional(&mut self) {
        let handle = self.handle;
        // SAFETY: `handle` is this live request.
        on_engine_thread(move || unsafe { margen_resload_request_make_unconditional(handle) })
    }

    /// Sets the body (shared with `body`, as the engine shares form data), or removes it.
    pub fn set_body(&mut self, body: Option<&FormData>) {
        let (handle, body) = (self.handle, body.map_or(0, |body| body.handle));
        // SAFETY: both are live engine objects; the request takes its own reference to the form data.
        on_engine_thread(move || unsafe { margen_resload_request_set_body(handle, body) })
    }
    /// The body without the contents of any files in it; `None` when the request has no body.
    pub fn body(&self) -> Option<Vec<u8>> {
        let handle = self.handle;
        on_engine_thread(move || {
            let (mut present, mut len) = (false, 0);
            // SAFETY: `handle` is this live request; the shim returns a malloc'ed copy.
            let body = unsafe { take_bytes(margen_resload_request_body(handle, &mut present, &mut len), len) };
            present.then_some(body)
        })
    }

    /// The request that following the redirect `response` to this request makes (Fetch, "HTTP-redirect fetch"):
    /// the `Location` URL resolved against the response URL, and a POST turned into a GET for 301 and 302, and any
    /// method but HEAD for 303, without the body. With `clear_referrer_on_https_to_http`, a redirect from https to
    /// http drops the `Referer`.
    pub fn redirected(&self, response: &Response, clear_referrer_on_https_to_http: bool) -> Request {
        let (handle, response) = (self.handle, response.handle);
        // SAFETY: both are live engine objects; the shim returns a new request.
        let handle = on_engine_thread(move || unsafe { margen_resload_request_redirected(handle, response, clear_referrer_on_https_to_http) });
        Request { handle }
    }
}

impl PartialEq for Request {
    /// The engine's request equality: URL, method, cache policy, timeout, headers, body and the other fields.
    fn eq(&self, other: &Request) -> bool {
        let (a, b) = (self.handle, other.handle);
        // SAFETY: both are live requests.
        on_engine_thread(move || unsafe { margen_resload_request_equal(a, b) })
    }
}

impl Drop for Request {
    fn drop(&mut self) {
        let handle = self.handle;
        // SAFETY: the request is not used after this.
        on_engine_thread(move || unsafe { margen_resload_request_free(handle) })
    }
}

/// A `Cache-Control` directive of a response.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum CacheDirective {
    NoCache,
    NoStore,
    Public,
    MustRevalidate,
    Immutable,
}

/// A `Content-Range` value: the byte range a partial response carries.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ContentRange {
    pub first: u64,
    pub last: u64,
    /// The length of the whole resource; `None` when the server does not know it (`*`).
    pub instance_length: Option<u64>,
}

impl ContentRange {
    /// Parses a `Content-Range` header value (`bytes 0-499/1234`); `None` when it is not a valid byte range.
    pub fn parse(value: &str) -> Option<ContentRange> {
        let value = value.to_owned();
        on_engine_thread(move || {
            let (mut first, mut last, mut instance) = (0, 0, 0);
            let (ptr, len) = text(&value);
            // SAFETY: the shim reads `len` bytes.
            let valid = unsafe { margen_resload_parse_content_range(ptr, len, &mut first, &mut last, &mut instance) };
            valid.then(|| ContentRange { first: first as u64, last: last as u64, instance_length: (instance != i64::MAX).then_some(instance as u64) })
        })
    }
}

/// A response: URL, status, MIME type, text encoding, header map and expected length (the engine's
/// `ResourceResponse`).
#[derive(Debug)]
pub struct Response {
    handle: usize,
}

impl Response {
    /// A response for `url` with a MIME type, an expected body length (`None` when unknown) and a text encoding
    /// name (`None` for none). The status is 0 until [`Response::set_status`].
    pub fn new(url: &str, mime_type: &str, expected_length: Option<u64>, encoding: Option<&str>) -> Response {
        let (url, mime_type, encoding) = (url.to_owned(), mime_type.to_owned(), encoding.unwrap_or("").to_owned());
        let expected_length = expected_length.map_or(-1, |length| length as i64);
        let handle = on_engine_thread(move || {
            let ((url_ptr, url_len), (mime_ptr, mime_len), (encoding_ptr, encoding_len)) = (text(&url), text(&mime_type), text(&encoding));
            // SAFETY: the shim copies the strings.
            unsafe { margen_resload_response_new(url_ptr, url_len, mime_ptr, mime_len, expected_length, encoding_ptr, encoding_len) }
        });
        Response { handle }
    }

    pub fn set_status(&mut self, code: u16, text_: &str) {
        let (handle, status_text) = (self.handle, text_.to_owned());
        on_engine_thread(move || {
            let (ptr, len) = text(&status_text);
            // SAFETY: `handle` is this live response.
            unsafe { margen_resload_response_set_status(handle, code.into(), ptr, len) }
        })
    }
    pub fn status(&self) -> u16 {
        let handle = self.handle;
        // SAFETY: `handle` is this live response.
        on_engine_thread(move || unsafe { margen_resload_response_status(handle) }) as u16
    }
    pub fn url(&self) -> String {
        get_string(self.handle, 0, margen_resload_response_get)
    }
    pub fn mime_type(&self) -> String {
        get_string(self.handle, 1, margen_resload_response_get)
    }
    /// The text encoding name; empty when there is none.
    pub fn text_encoding_name(&self) -> String {
        get_string(self.handle, 2, margen_resload_response_get)
    }
    pub fn status_text(&self) -> String {
        get_string(self.handle, 3, margen_resload_response_get)
    }
    /// The file name `Content-Disposition` suggests; empty when it suggests none.
    pub fn suggested_filename(&self) -> String {
        get_string(self.handle, 4, margen_resload_response_get)
    }
    /// The `Content-Range` of a partial (206) response, as the engine parsed it.
    pub fn content_range(&self) -> Option<ContentRange> {
        let value = get_string(self.handle, 5, margen_resload_response_get);
        if value.is_empty() {
            None
        } else {
            ContentRange::parse(&value)
        }
    }
    /// The expected body length; `None` when unknown.
    pub fn expected_content_length(&self) -> Option<u64> {
        let handle = self.handle;
        // SAFETY: `handle` is this live response.
        let length = on_engine_thread(move || unsafe { margen_resload_response_expected_content_length(handle) });
        (length >= 0).then_some(length as u64)
    }

    pub fn header(&self, name: &str) -> Option<String> {
        get_header(self.handle, name, margen_resload_response_header)
    }
    pub fn set_header(&mut self, name: &str, value: &str) {
        change_header(self.handle, 0, name, value, margen_resload_response_change_header)
    }
    pub fn add_header(&mut self, name: &str, value: &str) {
        change_header(self.handle, 1, name, value, margen_resload_response_change_header)
    }
    pub fn headers(&self) -> Vec<(String, String)> {
        list_headers(self.handle, margen_resload_response_headers)
    }

    fn flag(&self, flag: u32) -> bool {
        let handle = self.handle;
        // SAFETY: `handle` is this live response.
        on_engine_thread(move || unsafe { margen_resload_response_flag(handle, flag) })
    }
    /// A 2xx status.
    pub fn is_successful(&self) -> bool {
        self.flag(0)
    }
    /// A redirect status (301, 302, 303, 307, 308).
    pub fn is_redirection(&self) -> bool {
        self.flag(1)
    }
    /// `Content-Disposition: attachment`.
    pub fn is_attachment(&self) -> bool {
        self.flag(2)
    }
    /// Whether `Cache-Control` holds the directive.
    pub fn has_cache_directive(&self, directive: CacheDirective) -> bool {
        self.flag(3 + directive as u32)
    }
    /// `Cache-Control: max-age`, in seconds.
    pub fn max_age(&self) -> Option<f64> {
        let handle = self.handle;
        on_engine_thread(move || {
            let mut present = false;
            // SAFETY: `handle` is this live response.
            let max_age = unsafe { margen_resload_response_max_age(handle, &mut present) };
            present.then_some(max_age)
        })
    }
    /// How many seconds the response stays fresh, received at `received_at` (seconds since the Unix epoch): its
    /// `max-age`, else `Expires` minus `Date`, else a tenth of the time since `Last-Modified` (RFC 9111).
    pub fn freshness_lifetime(&self, received_at: f64) -> f64 {
        let handle = self.handle;
        // SAFETY: `handle` is this live response.
        on_engine_thread(move || unsafe { margen_resload_response_freshness_lifetime(handle, received_at) })
    }

    /// The headers of `request` that this response's `Vary` names, with the values `request` sends; `None` when
    /// the response varies on everything (`Vary: *`) and is never reused for another request.
    pub fn varying_request_headers(&self, request: &Request) -> Option<Vec<(String, String)>> {
        let (handle, request) = (self.handle, request.handle);
        on_engine_thread(move || {
            let (mut reusable, mut len) = (false, 0);
            // SAFETY: both are live engine objects; the shim returns a malloc'ed copy.
            let headers = pairs(&unsafe { take_bytes(margen_resload_varying_request_headers(request, handle, &mut reusable, &mut len).cast(), len) });
            reusable.then_some(headers)
        })
    }
    /// Whether this response, made for `original`, may answer `request` as far as `Vary` goes: `request` sends the
    /// same values for the headers it names.
    pub fn vary_matches(&self, original: &Request, request: &Request) -> bool {
        let (handle, original, request) = (self.handle, original.handle, request.handle);
        // SAFETY: all three are live engine objects.
        on_engine_thread(move || unsafe { margen_resload_varying_request_headers_match(original, handle, request) })
    }
}

impl Drop for Response {
    fn drop(&mut self) {
        let handle = self.handle;
        // SAFETY: the response is not used after this.
        on_engine_thread(move || unsafe { margen_resload_response_free(handle) })
    }
}

/// A file name from a server, made safe to save under: path separators and control characters replaced.
pub fn sanitize_suggested_filename(name: &str) -> String {
    let name = name.to_owned();
    on_engine_thread(move || {
        let mut len = 0;
        let (ptr, name_len) = text(&name);
        // SAFETY: the shim returns a malloc'ed copy.
        unsafe { take_string(margen_resload_sanitize_suggested_filename(ptr, name_len, &mut len), len) }
    })
}

/// One entry of a form data set.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum FormEntry {
    Text { name: String, value: String },
    /// A file: its name, its content type (empty for `application/octet-stream`) and the path its contents come
    /// from (`None` for an empty file).
    File { name: String, filename: String, content_type: String, path: Option<PathBuf> },
}

impl FormEntry {
    pub fn text(name: &str, value: &str) -> FormEntry {
        FormEntry::Text { name: name.into(), value: value.into() }
    }
    pub fn file(name: &str, filename: &str, content_type: &str, path: Option<&Path>) -> FormEntry {
        FormEntry::File { name: name.into(), filename: filename.into(), content_type: content_type.into(), path: path.map(Path::to_path_buf) }
    }
}

/// How a form data set is encoded (a form's `enctype`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum FormEncoding {
    /// `application/x-www-form-urlencoded`.
    UrlEncoded,
    /// `text/plain`.
    TextPlain,
    /// `multipart/form-data`, with a new boundary.
    MultiPart,
}

/// An encoded request body (the engine's `FormData`): bytes, and for multipart bodies the files whose contents
/// are read when the request is sent.
#[derive(Debug)]
pub struct FormData {
    handle: usize,
}

impl FormData {
    /// Encodes a form data set as a form submission does, with the form's character encoding (`UTF-8` when the name
    /// is not one the engine knows).
    pub fn encode(entries: &[FormEntry], encoding: &str, kind: FormEncoding) -> FormData {
        let (entries, encoding) = (entries.to_vec(), encoding.to_owned());
        let handle = on_engine_thread(move || {
            let paths: Vec<String> = entries
                .iter()
                .map(|entry| match entry {
                    FormEntry::File { path: Some(path), .. } => path.to_string_lossy().into_owned(),
                    _ => String::new(),
                })
                .collect();
            let empty = text("");
            let native: Vec<NativeFormEntry> = entries
                .iter()
                .zip(&paths)
                .map(|(entry, path)| {
                    let (path_ptr, path_len) = text(path);
                    match entry {
                        FormEntry::Text { name, value } => NativeFormEntry {
                            name: name.as_ptr().cast(),
                            name_len: name.len(),
                            value: value.as_ptr().cast(),
                            value_len: value.len(),
                            is_file: false,
                            content_type: empty.0,
                            content_type_len: 0,
                            path: empty.0,
                            path_len: 0,
                        },
                        FormEntry::File { name, filename, content_type, .. } => NativeFormEntry {
                            name: name.as_ptr().cast(),
                            name_len: name.len(),
                            value: filename.as_ptr().cast(),
                            value_len: filename.len(),
                            is_file: true,
                            content_type: content_type.as_ptr().cast(),
                            content_type_len: content_type.len(),
                            path: path_ptr,
                            path_len,
                        },
                    }
                })
                .collect();
            let (encoding_ptr, encoding_len) = text(&encoding);
            let kind = match kind {
                FormEncoding::UrlEncoded => 0,
                FormEncoding::TextPlain => 1,
                FormEncoding::MultiPart => 2,
            };
            // SAFETY: every pointer in `native` points into `entries` or `paths`, alive for the call; the shim copies.
            unsafe { margen_resload_form_data_encode(native.as_ptr(), native.len(), encoding_ptr, encoding_len, kind) }
        });
        FormData { handle }
    }

    /// A body of raw bytes.
    pub fn from_bytes(bytes: &[u8]) -> FormData {
        let bytes = bytes.to_vec();
        // SAFETY: the shim copies the bytes.
        let handle = on_engine_thread(move || unsafe { margen_resload_form_data_from_bytes(bytes.as_ptr(), bytes.len()) });
        FormData { handle }
    }

    /// The encoded bytes, without the contents of files.
    pub fn bytes(&self) -> Vec<u8> {
        let handle = self.handle;
        on_engine_thread(move || {
            let mut len = 0;
            // SAFETY: `handle` is this live form data; the shim returns a malloc'ed copy.
            unsafe { take_bytes(margen_resload_form_data_flatten(handle, &mut len), len) }
        })
    }
    /// The multipart boundary (what goes in `Content-Type: multipart/form-data; boundary=...`); `None` for other
    /// encodings.
    pub fn boundary(&self) -> Option<String> {
        let handle = self.handle;
        let boundary = on_engine_thread(move || {
            let mut len = 0;
            // SAFETY: as above.
            unsafe { take_string(margen_resload_form_data_boundary(handle, &mut len), len) }
        });
        (!boundary.is_empty()).then_some(boundary)
    }
    /// The length of the body as sent, the contents of files included.
    pub fn len(&self) -> u64 {
        let handle = self.handle;
        // SAFETY: `handle` is this live form data.
        on_engine_thread(move || unsafe { margen_resload_form_data_length(handle) })
    }
    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }
}

impl Drop for FormData {
    fn drop(&mut self) {
        let handle = self.handle;
        // SAFETY: this reference is not used after this.
        on_engine_thread(move || unsafe { margen_resload_form_data_release(handle) })
    }
}

/// A hash function of Subresource Integrity metadata.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HashAlgorithm {
    Sha256,
    Sha384,
    Sha512,
}

/// One hash expression of an `integrity` attribute.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct IntegrityHash {
    pub algorithm: HashAlgorithm,
    /// The base64 (or base64url) digest as written.
    pub digest: String,
}

/// Parses an `integrity` attribute (Subresource Integrity, "parse metadata"): the hash expressions with an
/// algorithm the engine supports, in order. `None` when it holds none, in which case every response matches.
pub fn parse_integrity(metadata: &str) -> Option<Vec<IntegrityHash>> {
    let metadata = metadata.to_owned();
    on_engine_thread(move || {
        let (mut none, mut len) = (false, 0);
        let (ptr, metadata_len) = text(&metadata);
        // SAFETY: the shim returns a malloc'ed copy.
        let parts = split_nul(&unsafe { take_bytes(margen_resload_parse_integrity(ptr, metadata_len, &mut none, &mut len).cast(), len) });
        if none {
            return None;
        }
        Some(
            parts
                .chunks(2)
                .filter_map(|pair| {
                    let algorithm = match pair[0].as_str() {
                        "sha256" => HashAlgorithm::Sha256,
                        "sha384" => HashAlgorithm::Sha384,
                        "sha512" => HashAlgorithm::Sha512,
                        _ => return None,
                    };
                    Some(IntegrityHash { algorithm, digest: pair.get(1).cloned().unwrap_or_default() })
                })
                .collect(),
        )
    })
}

/// The digest of `bytes` with an integrity hash function, as an `integrity` attribute or a Content Security Policy
/// hash source states it (before base64): 32, 48 or 64 bytes. The engine computes it itself (FIPS 180-4), with no
/// crypto library.
pub fn digest(algorithm: HashAlgorithm, bytes: &[u8]) -> Vec<u8> {
    let bytes = bytes.to_vec();
    let algorithm = match algorithm {
        HashAlgorithm::Sha256 => 0,
        HashAlgorithm::Sha384 => 1,
        HashAlgorithm::Sha512 => 2,
    };
    on_engine_thread(move || {
        let mut len = 0;
        // SAFETY: the shim reads `bytes` during the call and returns a malloc'ed copy of the digest.
        unsafe { take_bytes(margen_resload_digest(algorithm, bytes.as_ptr(), bytes.len(), &mut len), len) }
    })
}

/// A decoded `data:` URL.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DataUrl {
    pub mime_type: String,
    pub charset: String,
    /// The media type as written, normalized (`text/plain;charset=US-ASCII` when the URL gives none).
    pub content_type: String,
    pub body: Vec<u8>,
}

/// Decodes a `data:` URL (Fetch, "data: URL processor"); `None` when it is not a valid one.
pub fn decode_data_url(url: &str) -> Option<DataUrl> {
    let url = url.to_owned();
    on_engine_thread(move || {
        let (mut media_type, mut media_type_len, mut len) = (std::ptr::null_mut(), 0, 0);
        let (ptr, url_len) = text(&url);
        // SAFETY: the shim returns malloc'ed copies, or null.
        let body = unsafe { margen_resload_decode_data_url(ptr, url_len, &mut media_type, &mut media_type_len, &mut len) };
        if body.is_null() {
            return None;
        }
        let body = unsafe { take_bytes(body, len) };
        let parts = split_nul(&unsafe { take_bytes(media_type.cast(), media_type_len) });
        let part = |index: usize| parts.get(index).cloned().unwrap_or_default();
        Some(DataUrl { mime_type: part(0), charset: part(1), content_type: part(2), body })
    })
}

/// Identifies a cached resource, to compare what the memory cache returns with the resources the caller holds.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct ResourceId(usize);

/// A cached resource: the request, the response and the body, as the memory cache holds them. Either a raw resource
/// (the engine's `CachedRawResource`, which fetch() and XMLHttpRequest loads use; [`CachedResource::new`]) or an image
/// (`CachedImage`, which image elements and CSS images load; [`CachedResource::new_image`]).
#[derive(Debug)]
pub struct CachedResource {
    handle: usize,
}

impl CachedResource {
    /// A pending resource for `request` (a CORS-mode load) made by a document of `document_origin`
    /// (`https://example.com`).
    pub fn new(request: &Request, document_origin: &str) -> CachedResource {
        let (request, origin) = (request.handle, document_origin.to_owned());
        let handle = on_engine_thread(move || {
            let (ptr, len) = text(&origin);
            // SAFETY: `request` is a live request; the resource copies it.
            unsafe { margen_resload_resource_new(request, ptr, len) }
        });
        CachedResource { handle }
    }

    /// A pending image resource for `request`, made by a document of `document_origin`. This crate has no image layer
    /// (the drawable images and their decoders are above it), so the image loads and keeps its bytes but never gets an
    /// image: it has no content and an empty size, as an image whose data has not given a size yet.
    pub fn new_image(request: &Request, document_origin: &str) -> CachedResource {
        let (request, origin) = (request.handle, document_origin.to_owned());
        let handle = on_engine_thread(move || {
            let (ptr, len) = text(&origin);
            // SAFETY: `request` is a live request; the resource copies it.
            unsafe { margen_resload_image_new(request, ptr, len) }
        });
        CachedResource { handle }
    }

    /// Delivers the response and the body as a load would, and finishes the load. Clients are told.
    pub fn finish(&self, response: &Response, body: &[u8]) {
        let (handle, response, body) = (self.handle, response.handle, body.to_vec());
        // SAFETY: both are live engine objects; the resource copies the response and the body.
        on_engine_thread(move || unsafe { margen_resload_resource_finish(handle, response, body.as_ptr(), body.len()) })
    }

    pub fn id(&self) -> ResourceId {
        ResourceId(self.handle)
    }
    pub fn url(&self) -> String {
        get_string(self.handle, 0, margen_resload_resource_get)
    }
    /// The MIME type of the response it holds.
    pub fn mime_type(&self) -> String {
        get_string(self.handle, 1, margen_resload_resource_get)
    }
    pub fn status_text(&self) -> String {
        get_string(self.handle, 2, margen_resload_resource_get)
    }
    /// The body it holds; `None` before it has one.
    pub fn body(&self) -> Option<Vec<u8>> {
        let handle = self.handle;
        on_engine_thread(move || {
            let (mut present, mut len) = (false, 0);
            // SAFETY: `handle` is this live resource; the shim returns a malloc'ed copy.
            let body = unsafe { take_bytes(margen_resload_resource_body(handle, &mut present, &mut len), len) };
            present.then_some(body)
        })
    }

    fn size(&self, what: u32) -> u64 {
        let handle = self.handle;
        // SAFETY: `handle` is this live resource.
        on_engine_thread(move || unsafe { margen_resload_resource_size(handle, what) })
    }
    /// The size of its body.
    pub fn encoded_size(&self) -> u64 {
        self.size(0)
    }
    /// The bytes the memory cache counts for it: the body, decoded data and the object overhead.
    pub fn cache_size(&self) -> u64 {
        self.size(1)
    }
    pub fn client_count(&self) -> u64 {
        self.size(2)
    }

    fn flag(&self, flag: u32) -> bool {
        let handle = self.handle;
        // SAFETY: `handle` is this live resource.
        on_engine_thread(move || unsafe { margen_resload_resource_flag(handle, flag) })
    }
    pub fn in_cache(&self) -> bool {
        self.flag(0)
    }
    pub fn is_loaded(&self) -> bool {
        self.flag(1)
    }
    pub fn error_occurred(&self) -> bool {
        self.flag(2)
    }
    /// Whether the load counts as same-origin for CORS (same origin, or a CORS response that passed its check).
    pub fn is_cors_same_origin(&self) -> bool {
        self.flag(3)
    }
    pub fn is_cross_origin(&self) -> bool {
        self.flag(4)
    }
    /// Whether the response it holds is stale by the HTTP cache rules.
    pub fn is_expired(&self) -> bool {
        self.flag(5)
    }

    /// Whether the body it holds matches an `integrity` attribute (Subresource Integrity, "does response match
    /// metadataList"): metadata with no usable hash matches anything; otherwise the response must be eligible (CORS
    /// same-origin) and one of the strongest hashes must equal the body's digest.
    pub fn matches_integrity(&self, metadata: &str) -> bool {
        let (handle, metadata) = (self.handle, metadata.to_owned());
        on_engine_thread(move || {
            let (ptr, len) = text(&metadata);
            // SAFETY: `handle` is this live resource; the shim reads `metadata` during the call.
            unsafe { margen_resload_resource_matches_integrity(handle, ptr, len) }
        })
    }

    fn image_size(&self, what: u32, factor: f32) -> Option<(f32, f32)> {
        let handle = self.handle;
        on_engine_thread(move || {
            let (mut width, mut height) = (0.0, 0.0);
            // SAFETY: `handle` is this live resource.
            unsafe { margen_resload_image_size(handle, what, factor, &mut width, &mut height) }.then_some((width, height))
        })
    }
    /// For an image, its size as an element without a renderer lays it out, at a zoom `multiplier` (a non-empty side
    /// never shrinks below one pixel); `None` for a resource that is not an image.
    pub fn image_size_at_zoom(&self, multiplier: f32) -> Option<(f32, f32)> {
        self.image_size(0, multiplier)
    }
    /// For an image, the size its data gives at a pixel `density` (`HTMLImageElement.naturalWidth` and
    /// `naturalHeight`); `None` for a resource that is not an image.
    pub fn natural_image_size(&self, density: f32) -> Option<(f32, f32)> {
        self.image_size(1, density)
    }

    fn image_flag(&self, flag: u32) -> bool {
        let handle = self.handle;
        // SAFETY: `handle` is this live resource.
        on_engine_thread(move || unsafe { margen_resload_image_flag(handle, flag) })
    }
    /// Whether an image's bytes have become an image (always false here: no image layer is linked).
    pub fn has_image_content(&self) -> bool {
        self.image_flag(0)
    }
    /// Whether an image has something to draw: its content, the image layer's empty image while it has none, or the
    /// broken-image icon. False without an image layer.
    pub fn has_drawable_image(&self) -> bool {
        self.image_flag(1)
    }
    /// Whether an image failed and would draw the broken-image icon.
    pub fn will_paint_broken_image(&self) -> bool {
        self.image_flag(2)
    }

    /// Adds an image client (for an image resource; `false`, and nothing happens, for any other).
    pub fn attach_image_client(&self, client: &ImageClient) -> bool {
        let (handle, client) = (self.handle, client.handle);
        // SAFETY: both are live engine objects.
        on_engine_thread(move || unsafe { margen_resload_image_client_attach(handle, client, true) })
    }
    pub fn detach_image_client(&self, client: &ImageClient) -> bool {
        let (handle, client) = (self.handle, client.handle);
        // SAFETY: both are live engine objects.
        on_engine_thread(move || unsafe { margen_resload_image_client_attach(handle, client, false) })
    }

    /// Adds a client: the resource becomes live (in use by a page) and the cache keeps it when pruning dead ones.
    pub fn attach(&self, client: &Client) {
        let (handle, client) = (self.handle, client.handle);
        // SAFETY: both are live engine objects.
        on_engine_thread(move || unsafe { margen_resload_client_attach(handle, client, true) })
    }
    pub fn detach(&self, client: &Client) {
        let (handle, client) = (self.handle, client.handle);
        // SAFETY: both are live engine objects.
        on_engine_thread(move || unsafe { margen_resload_client_attach(handle, client, false) })
    }
}

impl Drop for CachedResource {
    fn drop(&mut self) {
        let handle = self.handle;
        // SAFETY: this reference is not used after this; the memory cache keeps its own.
        on_engine_thread(move || unsafe { margen_resload_resource_release(handle) })
    }
}

/// A client of cached resources: it keeps them live and records what they tell it.
#[derive(Debug)]
pub struct Client {
    handle: usize,
}

impl Client {
    pub fn new() -> Client {
        // SAFETY: the shim returns a new client.
        Client { handle: on_engine_thread(|| unsafe { margen_resload_client_new() }) }
    }
    fn count(&self, what: u32) -> u64 {
        let handle = self.handle;
        // SAFETY: `handle` is this live client.
        on_engine_thread(move || unsafe { margen_resload_client_count(handle, what) })
    }
    /// How many times resources told it they finished loading.
    pub fn finished_count(&self) -> u64 {
        self.count(0)
    }
    /// How many body bytes resources delivered to it.
    pub fn bytes_received(&self) -> u64 {
        self.count(1)
    }
}

impl Default for Client {
    fn default() -> Client {
        Client::new()
    }
}

impl Drop for Client {
    fn drop(&mut self) {
        let handle = self.handle;
        // SAFETY: this reference is not used after this.
        on_engine_thread(move || unsafe { margen_resload_client_release(handle) })
    }
}

/// A client of cached images (an image element or a renderer, in the engine): it keeps them live and records what they
/// tell it.
#[derive(Debug)]
pub struct ImageClient {
    handle: usize,
}

impl ImageClient {
    pub fn new() -> ImageClient {
        // SAFETY: the shim returns a new client.
        ImageClient { handle: on_engine_thread(|| unsafe { margen_resload_image_client_new() }) }
    }
    fn count(&self, what: u32) -> u64 {
        let handle = self.handle;
        // SAFETY: `handle` is this live client.
        on_engine_thread(move || unsafe { margen_resload_image_client_count(handle, what) })
    }
    /// How many times images told it they changed (more data, the end of the load, an error).
    pub fn image_changed_count(&self) -> u64 {
        self.count(0)
    }
    /// How many times images told it they finished loading.
    pub fn finished_count(&self) -> u64 {
        self.count(1)
    }
}

impl Default for ImageClient {
    fn default() -> ImageClient {
        ImageClient::new()
    }
}

impl Drop for ImageClient {
    fn drop(&mut self) {
        let handle = self.handle;
        // SAFETY: this reference is not used after this.
        on_engine_thread(move || unsafe { margen_resload_image_client_release(handle) })
    }
}

/// The process-wide memory cache (the engine's `MemoryCache`), keyed by URL without fragment and cache partition.
pub mod memory_cache {
    use super::*;

    /// Adds a resource. `false` when the cache does not take it (it is disabled, or the request is not a GET).
    pub fn add(resource: &CachedResource) -> bool {
        let handle = resource.handle;
        // SAFETY: `handle` is a live resource; the cache takes its own reference.
        on_engine_thread(move || unsafe { margen_resload_cache_add(handle) })
    }
    pub fn remove(resource: &CachedResource) {
        let handle = resource.handle;
        // SAFETY: `handle` is a live resource.
        on_engine_thread(move || unsafe { margen_resload_cache_remove(handle) })
    }
    /// The resource the cache holds for `request`.
    pub fn lookup(request: &Request) -> Option<ResourceId> {
        let handle = request.handle;
        // SAFETY: `handle` is a live request.
        let found = on_engine_thread(move || unsafe { margen_resload_cache_lookup(handle) });
        (found != 0).then_some(ResourceId(found))
    }
    /// The bytes the cache holds, live and dead resources together.
    pub fn size() -> u64 {
        // SAFETY: no arguments.
        on_engine_thread(|| unsafe { margen_resload_cache_size() })
    }
    /// The capacities, in bytes: the dead resources kept under memory pressure, the dead resources kept otherwise,
    /// and everything.
    pub fn set_capacities(min_dead: u32, max_dead: u32, total: u32) {
        // SAFETY: plain values.
        on_engine_thread(move || unsafe { margen_resload_cache_set_capacities(min_dead, max_dead, total) })
    }
    /// Evicts dead resources (no clients), least recently used first, until they fit the dead capacity.
    pub fn prune_dead() {
        // SAFETY: plain values.
        on_engine_thread(|| unsafe { margen_resload_cache_prune(0, 0) })
    }
    /// Evicts dead resources until they take at most `bytes`.
    pub fn prune_dead_to(bytes: u32) {
        // SAFETY: plain values.
        on_engine_thread(move || unsafe { margen_resload_cache_prune(1, bytes) })
    }
    /// Evicts every resource.
    pub fn evict_all() {
        // SAFETY: plain values.
        on_engine_thread(|| unsafe { margen_resload_cache_prune(2, 0) })
    }
}
