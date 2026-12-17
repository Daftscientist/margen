//! WebKit's web value types: URLs, security origins and the same-origin rules, URL scheme rules, registrable domains,
//! MIME types and `Content-Type` values, HTTP tokens, referrer policies, and the decoding of text resources.
//!
//! Every answer comes from the engine's own C++ (WTF's URL parser, WebCore's `SecurityOrigin`, `MIMETypeRegistry`,
//! `ParsedContentType`, `TextResourceDecoder` and so on), so it is the answer WebKit gives when it loads a page.
//! Results are plain Rust values.
//!
//! ```
//! use webdata::{is_same_origin, origin, Url};
//! let url = Url::parse_with_base("../img/logo.png?v=2", "https://example.com/docs/page.html").unwrap();
//! assert_eq!(url.as_str(), "https://example.com/img/logo.png?v=2");
//! assert_eq!(origin(url.as_str()).serialization, "https://example.com");
//! assert!(is_same_origin("https://example.com/a", "https://example.com:443/b"));
//! assert!(!is_same_origin("https://example.com/", "http://example.com/"));
//! ```

use std::os::raw::c_char;
use std::sync::mpsc;
use std::sync::{Mutex, OnceLock};

// The value types' native code needs WTF and the WebCore base; make sure their static library is part of the link.
extern crate margen_wtf;

extern "C" {
    fn margen_webdata_initialize();
    fn margen_webdata_string_free(s: *mut c_char);
    fn margen_webdata_url_part(
        base: *const c_char,
        base_len: usize,
        input: *const c_char,
        input_len: usize,
        part: u32,
        out: *mut *mut c_char,
        out_len: *mut usize,
        present: *mut bool,
    ) -> bool;
    fn margen_webdata_origin_serialization(url: *const c_char, len: usize, opaque: *mut bool, out_len: *mut usize) -> *mut c_char;
    fn margen_webdata_origin_relation(a: *const c_char, a_len: usize, b: *const c_char, b_len: usize, relation: u32) -> bool;
    fn margen_webdata_is_potentially_trustworthy(url: *const c_char, len: usize) -> bool;
    fn margen_webdata_registrable_domain(url: *const c_char, len: usize, out_len: *mut usize) -> *mut c_char;
    fn margen_webdata_scheme_has_rule(scheme: *const c_char, len: usize, rule: u32) -> bool;
    fn margen_webdata_mime_type_is(mime_type: *const c_char, len: usize, kind: u32) -> bool;
    fn margen_webdata_content_type_part(
        value: *const c_char,
        len: usize,
        part: u32,
        parameter: *const c_char,
        parameter_len: usize,
        out: *mut *mut c_char,
        out_len: *mut usize,
    ) -> bool;
    fn margen_webdata_is_http_token(token: *const c_char, len: usize) -> bool;
    fn margen_webdata_parse_referrer_policy(value: *const c_char, len: usize, policy: *mut u8) -> bool;
    fn margen_webdata_referrer_for_request(
        policy: u8,
        url: *const c_char,
        url_len: usize,
        referrer: *const c_char,
        referrer_len: usize,
        out_len: *mut usize,
    ) -> *mut c_char;
    fn margen_webdata_decode(
        bytes: *const u8,
        len: usize,
        kind: u8,
        default_encoding: *const c_char,
        default_encoding_len: usize,
        encoding: *mut *mut c_char,
        encoding_len: *mut usize,
        out_len: *mut usize,
    ) -> *mut c_char;
}

/// A parsed URL, split into its parts as the URL Standard defines them.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Url {
    href: String,
    /// The scheme, lowercased, without the `:` (`https`).
    pub scheme: String,
    /// The user name, percent-decoded; empty when there is none.
    pub username: String,
    /// The password, percent-decoded; empty when there is none.
    pub password: String,
    /// The host (a domain, an IPv4 address or a bracketed IPv6 address); empty for URLs without one.
    pub host: String,
    /// The port, or `None` when the URL has none or it is the scheme's default (443 for `https`).
    pub port: Option<u16>,
    /// The path (`/docs/page.html`).
    pub path: String,
    /// The query without the `?`, or `None` when the URL has no `?`.
    pub query: Option<String>,
    /// The fragment without the `#`, or `None` when the URL has no `#`.
    pub fragment: Option<String>,
}

impl Url {
    /// Parse an absolute URL. `None` when `input` is not a valid URL.
    pub fn parse(input: &str) -> Option<Url> {
        Url::parse_inner(input, "")
    }

    /// Parse `input` relative to the absolute URL `base`, as a link in a document at `base` is resolved.
    /// `None` when the result is not a valid URL (or `base` is not one).
    pub fn parse_with_base(input: &str, base: &str) -> Option<Url> {
        if base.is_empty() {
            return None;
        }
        Url::parse_inner(input, base)
    }

    fn parse_inner(input: &str, base: &str) -> Option<Url> {
        let (input, base) = (input.to_owned(), base.to_owned());
        on_engine_thread(move || {
            let part = |index: u32| -> (bool, String, bool) {
                let (mut out, mut len, mut present) = (std::ptr::null_mut(), 0, false);
                // SAFETY: the inputs are valid UTF-8 for their lengths; the shim returns a malloc'ed copy of `len` bytes.
                let valid = unsafe {
                    margen_webdata_url_part(
                        base.as_ptr().cast(),
                        base.len(),
                        input.as_ptr().cast(),
                        input.len(),
                        index,
                        &mut out,
                        &mut len,
                        &mut present,
                    )
                };
                (valid, unsafe { take_string(out, len) }, present)
            };
            let (valid, href, _) = part(0);
            if !valid {
                return None;
            }
            let optional = |index| {
                let (_, value, present) = part(index);
                present.then_some(value)
            };
            Some(Url {
                href,
                scheme: part(1).1,
                username: part(2).1,
                password: part(3).1,
                host: part(4).1,
                port: optional(5).map(|port| port.parse().expect("the engine formats ports as numbers")),
                path: part(6).1,
                query: optional(7),
                fragment: optional(8),
            })
        })
    }

    /// The whole URL, serialized.
    pub fn as_str(&self) -> &str {
        &self.href
    }
}

impl std::fmt::Display for Url {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(&self.href)
    }
}

/// The origin of a URL.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Origin {
    /// The origin serialized as the HTML Standard does (`https://example.com`, `http://localhost:8080`), or `null` for
    /// an opaque origin.
    pub serialization: String,
    /// Whether the origin is opaque (`data:` URLs, `about:blank`, unknown schemes, invalid URLs). An opaque origin is
    /// same-origin with nothing else, not even another opaque origin with the same serialization.
    pub opaque: bool,
}

/// The origin of `url`.
pub fn origin(url: &str) -> Origin {
    let url = url.to_owned();
    on_engine_thread(move || {
        let (mut opaque, mut len) = (false, 0);
        // SAFETY: the shim returns a malloc'ed UTF-8 copy of `len` bytes.
        let serialization =
            unsafe { take_string(margen_webdata_origin_serialization(url.as_ptr().cast(), url.len(), &mut opaque, &mut len), len) };
        Origin { serialization, opaque }
    })
}

fn origin_relation(a: &str, b: &str, relation: u32) -> bool {
    let (a, b) = (a.to_owned(), b.to_owned());
    // SAFETY: both inputs are valid UTF-8 for their lengths.
    on_engine_thread(move || unsafe { margen_webdata_origin_relation(a.as_ptr().cast(), a.len(), b.as_ptr().cast(), b.len(), relation) })
}

/// Whether the URLs `a` and `b` have the same origin (scheme, host and port). URLs with opaque origins are never
/// same-origin with each other.
pub fn is_same_origin(a: &str, b: &str) -> bool {
    origin_relation(a, b, 0)
}

/// Whether the URLs `a` and `b` are same-site: the same scheme and the same registrable domain
/// (`https://a.example.com` and `https://b.example.com` are).
pub fn is_same_site(a: &str, b: &str) -> bool {
    origin_relation(a, b, 1)
}

/// Whether a document at `document_url` may request `url` without CORS: the same scheme, host and port, or an
/// origin access allowlist entry allows it. Opaque origins (a `data:` URL, an invalid URL) may not be requested this
/// way, and a document with an opaque origin may request nothing this way.
pub fn can_request(document_url: &str, url: &str) -> bool {
    origin_relation(document_url, url, 2)
}

/// Whether a document at `document_url` may display `url` (in a frame, as an image): every scheme may be shown,
/// except local ones (`file:`) to non-local documents and display-isolated ones to other schemes.
///
/// A `file:` document displaying a `file:` URL is also checked against the file system (both files must be on the
/// same volume), as in WebKit; that check reads the disk.
pub fn can_display(document_url: &str, url: &str) -> bool {
    origin_relation(document_url, url, 3)
}

/// Whether the origin of `url` is potentially trustworthy (a secure context may come from it): `https:`, `wss:`,
/// `file:`, and `localhost` and loopback addresses over any scheme.
pub fn is_potentially_trustworthy(url: &str) -> bool {
    let url = url.to_owned();
    // SAFETY: the input is valid UTF-8 for its length.
    on_engine_thread(move || unsafe { margen_webdata_is_potentially_trustworthy(url.as_ptr().cast(), url.len()) })
}

/// The registrable domain of the URL's host: the part that decides which sites are the same site. `None` for URLs
/// without a host.
///
/// Margen carries no public suffix list, so the registrable domain of a name is its last two labels
/// (`a.b.example.co.uk` gives `co.uk`); IP addresses and single-label hosts are their own registrable domain.
pub fn registrable_domain(url: &str) -> Option<String> {
    let url = url.to_owned();
    on_engine_thread(move || {
        let mut len = 0;
        // SAFETY: the shim returns a malloc'ed UTF-8 copy of `len` bytes.
        let domain = unsafe { take_string(margen_webdata_registrable_domain(url.as_ptr().cast(), url.len(), &mut len), len) };
        (!domain.is_empty()).then_some(domain)
    })
}

/// A rule the engine applies to every URL of a scheme.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum SchemeRule {
    /// Content from the scheme counts as secure (`https`, `wss`, `about`, `data`, ...): it causes no mixed-content warning.
    Secure,
    /// The scheme names local resources (`file`): only local documents may load or display them.
    Local,
    /// Documents from the scheme get an opaque origin (`data`, `javascript`).
    NoAccess,
    /// Only documents from the same scheme may display the scheme's URLs.
    DisplayIsolated,
    /// The scheme supports CORS requests (`http`, `https`).
    CorsEnabled,
}

/// Whether `scheme` (lowercase, without the `:`) has `rule`.
pub fn scheme_has_rule(scheme: &str, rule: SchemeRule) -> bool {
    let scheme = scheme.to_owned();
    let rule = match rule {
        SchemeRule::Secure => 0,
        SchemeRule::Local => 1,
        SchemeRule::NoAccess => 2,
        SchemeRule::DisplayIsolated => 3,
        SchemeRule::CorsEnabled => 4,
    };
    // SAFETY: the input is valid UTF-8 for its length.
    on_engine_thread(move || unsafe { margen_webdata_scheme_has_rule(scheme.as_ptr().cast(), scheme.len(), rule) })
}

/// A family of MIME types the engine treats alike.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum MimeKind {
    /// An image format the engine decodes (`image/png`, `image/jpeg`, `image/gif`, `image/webp`, ...).
    Image,
    /// A JavaScript type (`text/javascript`, `application/ecmascript`, ...).
    JavaScript,
    /// A JSON type (`application/json`, `text/json`).
    Json,
    /// A style sheet type (`text/css`).
    StyleSheet,
    /// A font type (`font/woff2`, `application/font-sfnt`, ...).
    Font,
    /// An XML type (`text/xml`, `application/xhtml+xml`, `image/svg+xml`, any `+xml` type).
    Xml,
    /// A text type (`text/plain`, any `text/*` the engine shows, JSON, JavaScript).
    Text,
    /// An image, a video or SVG.
    ImageVideoOrSvg,
}

/// Whether `mime_type` (a type/subtype without parameters, any case) is of `kind`.
pub fn is_mime_type(mime_type: &str, kind: MimeKind) -> bool {
    let mime_type = mime_type.to_owned();
    let kind = match kind {
        MimeKind::Image => 0,
        MimeKind::JavaScript => 1,
        MimeKind::Json => 2,
        MimeKind::StyleSheet => 3,
        MimeKind::Font => 4,
        MimeKind::Xml => 5,
        MimeKind::Text => 6,
        MimeKind::ImageVideoOrSvg => 7,
    };
    // SAFETY: the input is valid UTF-8 for its length.
    on_engine_thread(move || unsafe { margen_webdata_mime_type_is(mime_type.as_ptr().cast(), mime_type.len(), kind) })
}

/// A parsed `Content-Type` value (a MIME type with parameters), as the MIME Sniffing Standard parses it.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ContentType {
    value: String,
    essence: String,
    charset: Option<String>,
    serialization: String,
}

impl ContentType {
    /// Parse a `Content-Type` value such as `text/html; charset="utf-8"`. `None` when it is not a valid MIME type.
    pub fn parse(value: &str) -> Option<ContentType> {
        let value = value.to_owned();
        on_engine_thread(move || {
            let essence = content_type_part(&value, 0, "")?;
            let charset = content_type_part(&value, 1, "").filter(|charset| !charset.is_empty());
            let serialization = content_type_part(&value, 2, "")?;
            Some(ContentType { value, essence, charset, serialization })
        })
    }

    /// The type and subtype, lowercased (`text/html`).
    pub fn essence(&self) -> &str {
        &self.essence
    }

    /// The `charset` parameter, if there is one.
    pub fn charset(&self) -> Option<&str> {
        self.charset.as_deref()
    }

    /// The value of the parameter `name`, if there is one. Parameter names are case-insensitive (the parser
    /// lowercases them), so `name` is lowercased before the lookup.
    pub fn parameter(&self, name: &str) -> Option<String> {
        let (value, name) = (self.value.clone(), name.to_ascii_lowercase());
        on_engine_thread(move || content_type_part(&value, 3, &name)).filter(|value| !value.is_empty())
    }
}

impl std::fmt::Display for ContentType {
    /// The value in its normalized form: lowercase type, subtype and parameter names, quoted only where needed.
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(&self.serialization)
    }
}

/// One part of a `Content-Type` value; runs on the engine thread.
fn content_type_part(value: &str, part: u32, parameter: &str) -> Option<String> {
    let (mut out, mut len) = (std::ptr::null_mut(), 0);
    // SAFETY: the inputs are valid UTF-8 for their lengths; the shim returns a malloc'ed copy of `len` bytes.
    let valid = unsafe {
        margen_webdata_content_type_part(
            value.as_ptr().cast(),
            value.len(),
            part,
            parameter.as_ptr().cast(),
            parameter.len(),
            &mut out,
            &mut len,
        )
    };
    let text = unsafe { take_string(out, len) };
    valid.then_some(text)
}

/// Whether `token` is a valid HTTP token (RFC 7230), the syntax of header names, methods and MIME type parts.
pub fn is_http_token(token: &str) -> bool {
    let token = token.to_owned();
    // SAFETY: the input is valid UTF-8 for its length.
    on_engine_thread(move || unsafe { margen_webdata_is_http_token(token.as_ptr().cast(), token.len()) })
}

/// A referrer policy: how much of a page's URL its requests send as the `Referer` header.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum ReferrerPolicy {
    /// The empty policy: the default applies.
    EmptyString = 0,
    NoReferrer = 1,
    NoReferrerWhenDowngrade = 2,
    SameOrigin = 3,
    Origin = 4,
    StrictOrigin = 5,
    OriginWhenCrossOrigin = 6,
    /// The default policy.
    StrictOriginWhenCrossOrigin = 7,
    UnsafeUrl = 8,
}

impl ReferrerPolicy {
    const ALL: [ReferrerPolicy; 9] = [
        ReferrerPolicy::EmptyString,
        ReferrerPolicy::NoReferrer,
        ReferrerPolicy::NoReferrerWhenDowngrade,
        ReferrerPolicy::SameOrigin,
        ReferrerPolicy::Origin,
        ReferrerPolicy::StrictOrigin,
        ReferrerPolicy::OriginWhenCrossOrigin,
        ReferrerPolicy::StrictOriginWhenCrossOrigin,
        ReferrerPolicy::UnsafeUrl,
    ];

    /// Parse a `Referrer-Policy` header value. Of a comma-separated list the last known policy wins; `None` when the
    /// value names no known policy.
    pub fn parse_header(value: &str) -> Option<ReferrerPolicy> {
        let value = value.to_owned();
        on_engine_thread(move || {
            let mut raw = 0;
            // SAFETY: the input is valid UTF-8 for its length.
            unsafe { margen_webdata_parse_referrer_policy(value.as_ptr().cast(), value.len(), &mut raw) }
                .then(|| ReferrerPolicy::ALL.into_iter().find(|policy| *policy as u8 == raw).expect("a known referrer policy"))
        })
    }

    /// The `Referer` header a request for `url` from a page at `referrer` sends under this policy, or `None` when it
    /// sends none. The page's URL loses its fragment and credentials first, as in every request.
    pub fn referrer_for(self, url: &str, referrer: &str) -> Option<String> {
        let (url, referrer) = (url.to_owned(), referrer.to_owned());
        on_engine_thread(move || {
            let mut len = 0;
            // SAFETY: the inputs are valid UTF-8 for their lengths; the shim returns a malloc'ed copy of `len` bytes.
            let header = unsafe {
                take_string(
                    margen_webdata_referrer_for_request(
                        self as u8,
                        url.as_ptr().cast(),
                        url.len(),
                        referrer.as_ptr().cast(),
                        referrer.len(),
                        &mut len,
                    ),
                    len,
                )
            };
            (!header.is_empty()).then_some(header)
        })
    }
}

/// What kind of text resource is decoded; each kind looks for its own encoding declaration.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum TextKind {
    /// Plain text: only a byte order mark overrides the default encoding.
    PlainText,
    /// A style sheet: a byte order mark or a leading `@charset "...";` rule.
    Css,
    /// An XML document: a byte order mark or the `encoding` of the XML declaration. It starts from UTF-8 whatever the
    /// default encoding is.
    Xml,
}

/// Text decoded from bytes, with the encoding that was used.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Decoded {
    pub text: String,
    /// The engine's name of the encoding used (`UTF-8`, `windows-1252`, `Shift_JIS`, ...).
    pub encoding: String,
}

/// Decode a whole text resource. `default_encoding` is an encoding label (`utf-8`, `latin1`, `windows-1251`, ...),
/// for example the charset of the response's `Content-Type`; an empty or unknown label means windows-1252. XML starts
/// from UTF-8 whatever the default is. Invalid byte sequences become U+FFFD.
///
/// HTML is not decoded here: finding an HTML document's `<meta charset>` needs the HTML tokenizer, which is in a
/// crate above this one.
pub fn decode(bytes: &[u8], kind: TextKind, default_encoding: &str) -> Decoded {
    let (bytes, default_encoding) = (bytes.to_vec(), default_encoding.to_owned());
    let kind = match kind {
        TextKind::PlainText => 0,
        TextKind::Css => 1,
        TextKind::Xml => 2,
    };
    on_engine_thread(move || {
        let (mut encoding, mut encoding_len, mut len) = (std::ptr::null_mut(), 0, 0);
        // SAFETY: the inputs are valid for their lengths; the shim returns malloc'ed UTF-8 copies.
        let text = unsafe {
            take_string(
                margen_webdata_decode(
                    bytes.as_ptr(),
                    bytes.len(),
                    kind,
                    default_encoding.as_ptr().cast(),
                    default_encoding.len(),
                    &mut encoding,
                    &mut encoding_len,
                    &mut len,
                ),
                len,
            )
        };
        Decoded { text, encoding: unsafe { take_string(encoding, encoding_len) } }
    })
}

/// Copy a malloc'ed UTF-8 buffer of `len` bytes from the shim into a `String` and free it.
unsafe fn take_string(ptr: *mut c_char, len: usize) -> String {
    let bytes = std::slice::from_raw_parts(ptr.cast::<u8>(), len);
    let out = String::from_utf8_lossy(bytes).into_owned();
    margen_webdata_string_free(ptr);
    out
}

type Job = Box<dyn FnOnce() + Send>;

/// The engine's strings are not shared between threads and its registries are built lazily on first use, so every
/// call runs on one engine thread that the crate starts on first use. Calls from any thread are serialized onto it.
fn on_engine_thread<T: Send + 'static>(job: impl FnOnce() -> T + Send + 'static) -> T {
    static ENGINE: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    let sender = ENGINE.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<Job>();
        std::thread::Builder::new()
            .name("webdata engine".into())
            .spawn(move || {
                unsafe { margen_webdata_initialize() };
                for job in rx {
                    job();
                }
            })
            .expect("spawn the webdata engine thread");
        Mutex::new(tx)
    });
    let (done_tx, done_rx) = mpsc::channel();
    sender
        .lock()
        .expect("the webdata engine thread is running")
        .send(Box::new(move || {
            let _ = done_tx.send(job());
        }))
        .expect("the webdata engine thread is running");
    done_rx.recv().expect("the webdata engine thread answered")
}
