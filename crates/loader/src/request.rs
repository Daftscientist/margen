// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! What a load asks for and what comes back: [`Request`], [`Response`] and [`LoadError`].

use alloc::string::{String, ToString};
use alloc::vec::Vec;
use core::fmt;

/// What a request is for, as the engine's loader decides it from the place that asked.
///
/// The kind decides which Content-Security-Policy directive applies (`style-src`, `font-src`, `img-src`, ...), and a
/// host can allow or refuse whole kinds through [`crate::Controls`].
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
#[repr(u32)]
pub enum Kind {
    /// A style sheet: `<link rel=stylesheet>`, `@import`, an `<?xml-stylesheet?>` instruction.
    Style = 0,
    /// A font: an `@font-face` `src`.
    Font = 1,
    /// An image: `<img>`, `background-image`, `list-style-image`, `<image>` in SVG.
    Image = 2,
    /// The data of an `<object>` or `<embed>`.
    Object = 3,
    /// An SVG document referenced from another document: `<use href=other.svg#id>`, SVG filters and masks by URL.
    SvgDocument = 4,
    /// Anything else the engine loads (`<link rel=preload>` of other types, prefetches).
    Other = 5,
}

impl Kind {
    /// Every kind, in the order of their numbers.
    pub const ALL: [Kind; 6] = [Kind::Style, Kind::Font, Kind::Image, Kind::Object, Kind::SvgDocument, Kind::Other];

    /// The kind's name: `"style"`, `"font"`, `"image"`, `"object"`, `"svg"` or `"other"`.
    pub fn name(self) -> &'static str {
        match self {
            Kind::Style => "style",
            Kind::Font => "font",
            Kind::Image => "image",
            Kind::Object => "object",
            Kind::SvgDocument => "svg",
            Kind::Other => "other",
        }
    }

    /// The kind with this name (as [`Kind::name`] gives it).
    pub fn from_name(name: &str) -> Option<Kind> {
        Kind::ALL.into_iter().find(|kind| kind.name() == name)
    }

    /// The kind with this number (its C value, `MARGEN_LOAD_KIND_*`).
    pub fn from_raw(raw: u32) -> Option<Kind> {
        Kind::ALL.get(raw as usize).copied()
    }
}

impl fmt::Display for Kind {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(self.name())
    }
}

/// The request's mode, as in the Fetch standard: whether a cross-origin response must pass the CORS check.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u32)]
pub enum Mode {
    /// Cross-origin responses are used without a CORS check (style sheets and images without `crossorigin`).
    NoCors = 0,
    /// A cross-origin response must allow the requesting origin (`Access-Control-Allow-Origin`): fonts, and elements
    /// with a `crossorigin` attribute.
    Cors = 1,
    /// Only same-origin URLs may be requested.
    SameOrigin = 2,
}

impl Mode {
    /// `"no-cors"`, `"cors"` or `"same-origin"`.
    pub fn name(self) -> &'static str {
        match self {
            Mode::NoCors => "no-cors",
            Mode::Cors => "cors",
            Mode::SameOrigin => "same-origin",
        }
    }

    /// The mode with this number (its C value, `MARGEN_LOAD_MODE_*`).
    pub fn from_raw(raw: u32) -> Option<Mode> {
        match raw {
            0 => Some(Mode::NoCors),
            1 => Some(Mode::Cors),
            2 => Some(Mode::SameOrigin),
            _ => None,
        }
    }
}

/// A request the engine makes: the URL (already resolved against the document's base URL), what it is for, and the
/// headers the engine sets. A hook answers it with a [`Response`] or a [`LoadError`].
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Request {
    /// The absolute URL.
    pub url: String,
    /// `"GET"` for every load the engine makes today.
    pub method: String,
    pub kind: Kind,
    pub mode: Mode,
    /// Request headers, in order (`Accept`, `Origin` for CORS requests, `Referer` when the referrer policy gives one).
    pub headers: Vec<(String, String)>,
    /// The serialized origin of the document that asked (`"https://example.com"`), or `None` for an opaque origin.
    pub origin: Option<String>,
    /// How many redirects led to this request: 0 for the first.
    pub redirects: u32,
}

impl Request {
    /// A `GET` request for `url` of kind `kind`, in no-cors mode, with no headers and no origin.
    pub fn get(url: impl Into<String>, kind: Kind) -> Request {
        Request { url: url.into(), method: "GET".to_string(), kind, mode: Mode::NoCors, headers: Vec::new(), origin: None, redirects: 0 }
    }

    /// The value of the first header named `name` (compared without regard to ASCII case).
    pub fn header(&self, name: &str) -> Option<&str> {
        find_header(&self.headers, name)
    }

    /// Sets header `name` to `value`, replacing every earlier header of that name.
    pub fn set_header(&mut self, name: &str, value: &str) {
        set_header(&mut self.headers, name, value);
    }

    /// The key that identifies this request in a cache or a recording: the method and the URL.
    pub fn key(&self) -> String {
        let mut key = String::with_capacity(self.method.len() + 1 + self.url.len());
        key.push_str(&self.method);
        key.push(' ');
        key.push_str(&self.url);
        key
    }
}

/// What a hook gives back for a request that reached a server (or a file): any status, including errors such as 404
/// and redirects (a 3xx status with a `Location` header, which the engine follows).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Response {
    /// The URL the response is for. Empty means the request's URL.
    pub url: String,
    /// The HTTP status: 200 for a successful load. A hook for a source with no statuses (files) uses 200.
    pub status: u16,
    pub status_text: String,
    /// Response headers, in order. `Content-Type` decides how a style sheet is decoded and whether an image is one;
    /// `Access-Control-Allow-Origin` decides the CORS check.
    pub headers: Vec<(String, String)>,
    /// The body.
    pub body: Vec<u8>,
}

impl Response {
    /// A `200 OK` response with this content type and body.
    pub fn ok(content_type: &str, body: impl Into<Vec<u8>>) -> Response {
        let mut response = Response::with_status(200, body);
        response.set_header("Content-Type", content_type);
        response
    }

    /// A response with this status and body and no headers. The status text is the usual one for the status.
    pub fn with_status(status: u16, body: impl Into<Vec<u8>>) -> Response {
        Response { url: String::new(), status, status_text: reason_phrase(status).to_string(), headers: Vec::new(), body: body.into() }
    }

    /// A redirect (`status` is 301, 302, 303, 307 or 308) to `location`, relative to the request's URL or absolute.
    pub fn redirect(status: u16, location: &str) -> Response {
        let mut response = Response::with_status(status, Vec::new());
        response.set_header("Location", location);
        response
    }

    /// The value of the first header named `name` (compared without regard to ASCII case).
    pub fn header(&self, name: &str) -> Option<&str> {
        find_header(&self.headers, name)
    }

    /// Sets header `name` to `value`, replacing every earlier header of that name. Returns the response, to chain.
    pub fn set_header(&mut self, name: &str, value: &str) -> &mut Response {
        set_header(&mut self.headers, name, value);
        self
    }

    /// The `Content-Type` header, if any.
    pub fn content_type(&self) -> Option<&str> {
        self.header("Content-Type")
    }

    /// Whether the status is in 200..=299.
    pub fn is_success(&self) -> bool {
        (200..300).contains(&self.status)
    }

    /// Whether this is a redirect the engine follows: 301, 302, 303, 307 or 308 with a `Location` header.
    pub fn is_redirect(&self) -> bool {
        matches!(self.status, 301 | 302 | 303 | 307 | 308) && self.header("Location").is_some()
    }
}

/// Why a load gave no response.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u32)]
pub enum ErrorKind {
    /// The source could not be reached or failed while sending (a network error, a file that could not be read).
    Network = 0,
    /// A rule refused the request before it was made: the hook's own rules, a [`crate::Controls`] allow or deny list,
    /// private-address blocking. With no hook at all, every request that is not a `data:` URL is refused too.
    Refused = 1,
    /// The request, or the page it belongs to, took longer than its time limit.
    Timeout = 2,
    /// A limit of [`crate::Limits`] was reached: bytes, requests, redirects.
    LimitExceeded = 3,
    /// Nothing is there: a file that does not exist, a request missing from a recording.
    NotFound = 4,
    /// The request was given up before an answer came: the hook dropped it, or the page was closed.
    Cancelled = 5,
}

impl ErrorKind {
    /// `"network"`, `"refused"`, `"timeout"`, `"limit-exceeded"`, `"not-found"` or `"cancelled"`.
    pub fn name(self) -> &'static str {
        match self {
            ErrorKind::Network => "network",
            ErrorKind::Refused => "refused",
            ErrorKind::Timeout => "timeout",
            ErrorKind::LimitExceeded => "limit-exceeded",
            ErrorKind::NotFound => "not-found",
            ErrorKind::Cancelled => "cancelled",
        }
    }

    /// The kind with this number (its C value, `MARGEN_LOAD_ERROR_*`).
    pub fn from_raw(raw: u32) -> Option<ErrorKind> {
        [ErrorKind::Network, ErrorKind::Refused, ErrorKind::Timeout, ErrorKind::LimitExceeded, ErrorKind::NotFound, ErrorKind::Cancelled].get(raw as usize).copied()
    }
}

/// A load that gave no response, with the reason in words.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct LoadError {
    pub kind: ErrorKind,
    pub message: String,
}

impl LoadError {
    pub fn new(kind: ErrorKind, message: impl Into<String>) -> LoadError {
        LoadError { kind, message: message.into() }
    }
}

impl fmt::Display for LoadError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}: {}", self.kind.name(), self.message)
    }
}

/// What a load ends with.
pub type LoadResult = Result<Response, LoadError>;

pub(crate) fn find_header<'a>(headers: &'a [(String, String)], name: &str) -> Option<&'a str> {
    headers.iter().find(|(n, _)| n.eq_ignore_ascii_case(name)).map(|(_, v)| v.as_str())
}

pub(crate) fn set_header(headers: &mut Vec<(String, String)>, name: &str, value: &str) {
    headers.retain(|(n, _)| !n.eq_ignore_ascii_case(name));
    headers.push((name.to_string(), value.to_string()));
}

/// The usual reason phrase of an HTTP status, or `""`.
pub fn reason_phrase(status: u16) -> &'static str {
    match status {
        200 => "OK",
        201 => "Created",
        204 => "No Content",
        206 => "Partial Content",
        301 => "Moved Permanently",
        302 => "Found",
        303 => "See Other",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        410 => "Gone",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        _ => "",
    }
}
