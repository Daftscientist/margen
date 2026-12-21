//! Every test here calls the engine's own C++ through the crate's C shim.

use webdata::{
    can_display, can_request, decode, is_http_token, is_mime_type, is_potentially_trustworthy, is_same_origin, is_same_site, origin,
    registrable_domain, scheme_has_rule, ContentType, MimeKind, ReferrerPolicy, SchemeRule, TextKind, Url,
};

#[test]
fn urls_are_parsed_into_their_parts() {
    let url = Url::parse("HTTPS://user:pa%20ss@Example.COM:8443/a/./b/../c?x=1&y=2#frag").expect("valid");
    assert_eq!(url.scheme, "https");
    assert_eq!(url.username, "user");
    assert_eq!(url.password, "pa ss");
    assert_eq!(url.host, "example.com");
    assert_eq!(url.port, Some(8443));
    assert_eq!(url.path, "/a/c");
    assert_eq!(url.query.as_deref(), Some("x=1&y=2"));
    assert_eq!(url.fragment.as_deref(), Some("frag"));
    assert_eq!(url.as_str(), "https://user:pa%20ss@example.com:8443/a/c?x=1&y=2#frag");

    // The default port is dropped; an absent query or fragment is not an empty one.
    let url = Url::parse("http://example.com:80/?#").expect("valid");
    assert_eq!(url.port, None);
    assert_eq!(url.as_str(), "http://example.com/?#");
    assert_eq!(url.query.as_deref(), Some(""));
    assert_eq!(url.fragment.as_deref(), Some(""));
    let url = Url::parse("http://example.com/").expect("valid");
    assert_eq!((url.query, url.fragment), (None, None));

    // Hosts are normalized: IPv4 numbers, IPv6 compression, IDNA.
    assert_eq!(Url::parse("http://0x7f.1/").expect("valid").host, "127.0.0.1");
    assert_eq!(Url::parse("http://[0:0:0:0:0:0:0:1]/").expect("valid").host, "[::1]");
    assert_eq!(Url::parse("http://bücher.example/").expect("valid").host, "xn--bcher-kva.example");

    // URLs without a host.
    let url = Url::parse("data:text/plain,hello").expect("valid");
    assert_eq!((url.scheme.as_str(), url.host.as_str(), url.path.as_str()), ("data", "", "text/plain,hello"));
}

#[test]
fn invalid_urls_are_rejected() {
    assert_eq!(Url::parse(""), None);
    assert_eq!(Url::parse("no scheme here"), None);
    assert_eq!(Url::parse("http://exa mple.com/"), None);
    assert_eq!(Url::parse("http://[::1/"), None);
    assert_eq!(Url::parse("https://example.com:99999/"), None);
    // A relative reference needs a base.
    assert_eq!(Url::parse("/path"), None);
    assert_eq!(Url::parse_with_base("/path", ""), None);
}

#[test]
fn relative_references_resolve_against_a_base() {
    let base = "https://example.com/docs/guide/page.html?q#top";
    let resolve = |input| Url::parse_with_base(input, base).expect("valid").as_str().to_owned();
    assert_eq!(resolve("other.html"), "https://example.com/docs/guide/other.html");
    assert_eq!(resolve("../img/a.png"), "https://example.com/docs/img/a.png");
    assert_eq!(resolve("/root"), "https://example.com/root");
    assert_eq!(resolve("//cdn.example.net/x.js"), "https://cdn.example.net/x.js");
    assert_eq!(resolve("?other"), "https://example.com/docs/guide/page.html?other");
    assert_eq!(resolve("#section"), "https://example.com/docs/guide/page.html?q#section");
    assert_eq!(resolve("mailto:someone@example.com"), "mailto:someone@example.com");
}

#[test]
fn origins_are_serialized_as_the_html_standard_does() {
    assert_eq!(origin("https://example.com/path?q#f"), webdata::Origin { serialization: "https://example.com".into(), opaque: false });
    assert_eq!(origin("http://example.com:8080/").serialization, "http://example.com:8080");
    // The default port is not part of the serialization.
    assert_eq!(origin("https://example.com:443/").serialization, "https://example.com");
    // data: URLs and invalid URLs have opaque origins.
    for url in ["data:text/html,<p>hi", "not a url"] {
        let opaque = origin(url);
        assert!(opaque.opaque, "{url}");
        assert_eq!(opaque.serialization, "null", "{url}");
    }
    // A blob: URL has the origin of the document that created it.
    assert_eq!(origin("blob:https://example.com/0d8e4f4c-5a46-4b30-b1b8-3a0b5f4c9b1d").serialization, "https://example.com");
}

#[test]
fn same_origin_compares_scheme_host_and_port() {
    assert!(is_same_origin("https://example.com/a", "https://example.com/b?c#d"));
    assert!(is_same_origin("https://example.com/", "https://EXAMPLE.com:443/"));
    assert!(!is_same_origin("https://example.com/", "http://example.com/"));
    assert!(!is_same_origin("https://example.com/", "https://www.example.com/"));
    assert!(!is_same_origin("https://example.com/", "https://example.com:8443/"));
    // Two opaque origins are never the same origin, even with the same URL.
    assert!(!is_same_origin("data:text/plain,a", "data:text/plain,a"));
}

#[test]
fn same_site_compares_scheme_and_registrable_domain() {
    assert!(is_same_site("https://a.example.com/", "https://b.example.com/"));
    assert!(is_same_site("https://example.com/", "https://example.com:8443/"));
    assert!(!is_same_site("https://a.example.com/", "http://a.example.com/"));
    assert!(!is_same_site("https://example.com/", "https://example.org/"));
}

#[test]
fn registrable_domains_and_trustworthy_origins() {
    assert_eq!(registrable_domain("https://www.example.com/").as_deref(), Some("example.com"));
    assert_eq!(registrable_domain("https://a.b.c.example.org/").as_deref(), Some("example.org"));
    assert_eq!(registrable_domain("http://localhost:3000/").as_deref(), Some("localhost"));
    assert_eq!(registrable_domain("http://192.168.0.1/").as_deref(), Some("192.168.0.1"));
    assert_eq!(registrable_domain("data:text/plain,x"), None);

    assert!(is_potentially_trustworthy("https://example.com/"));
    assert!(is_potentially_trustworthy("wss://example.com/"));
    assert!(is_potentially_trustworthy("http://localhost:8080/"));
    assert!(is_potentially_trustworthy("http://127.0.0.1/"));
    assert!(is_potentially_trustworthy("http://[::1]/"));
    assert!(!is_potentially_trustworthy("http://example.com/"));
    assert!(!is_potentially_trustworthy("data:text/plain,x"));
}

#[test]
fn requests_and_display_follow_the_origin_and_scheme_rules() {
    // A document may request its own origin, not another one.
    assert!(can_request("https://example.com/page", "https://example.com/data.json"));
    assert!(!can_request("https://example.com/page", "https://api.example.com/data.json"));
    assert!(!can_request("https://example.com/page", "http://example.com/data.json"));
    // Opaque origins: a data: URL cannot be requested without CORS, and a data: document can request nothing that way.
    assert!(!can_request("https://example.com/page", "data:text/plain,x"));
    assert!(!can_request("data:text/html,<p>", "https://example.com/data.json"));

    // Any document may display web content; only local documents may display local files.
    assert!(can_display("https://example.com/page", "https://other.example/img.png"));
    assert!(!can_display("https://example.com/page", "file:///etc/hosts"));
    assert!(can_display("file:///home/user/page.html", "https://example.com/img.png"));

    assert!(scheme_has_rule("https", SchemeRule::Secure));
    assert!(!scheme_has_rule("http", SchemeRule::Secure));
    assert!(scheme_has_rule("file", SchemeRule::Local));
    assert!(!scheme_has_rule("https", SchemeRule::Local));
    assert!(scheme_has_rule("data", SchemeRule::NoAccess));
    assert!(!scheme_has_rule("https", SchemeRule::NoAccess));
    assert!(scheme_has_rule("http", SchemeRule::CorsEnabled));
    assert!(scheme_has_rule("https", SchemeRule::CorsEnabled));
    assert!(!scheme_has_rule("ftp", SchemeRule::CorsEnabled));
    assert!(!scheme_has_rule("https", SchemeRule::DisplayIsolated));
}

#[test]
fn mime_types_are_classified() {
    for image in ["image/png", "image/jpeg", "image/gif", "IMAGE/PNG"] {
        assert!(is_mime_type(image, MimeKind::Image), "{image}");
    }
    assert!(!is_mime_type("text/html", MimeKind::Image));
    assert!(is_mime_type("image/svg+xml", MimeKind::ImageVideoOrSvg));

    for script in ["text/javascript", "application/javascript", "application/ecmascript", "text/jscript"] {
        assert!(is_mime_type(script, MimeKind::JavaScript), "{script}");
    }
    assert!(!is_mime_type("text/plain", MimeKind::JavaScript));

    assert!(is_mime_type("application/json", MimeKind::Json));
    assert!(is_mime_type("text/css", MimeKind::StyleSheet));
    assert!(!is_mime_type("text/plain", MimeKind::StyleSheet));
    assert!(is_mime_type("font/woff2", MimeKind::Font));
    assert!(!is_mime_type("image/png", MimeKind::Font));

    for xml in ["text/xml", "application/xml", "application/xhtml+xml", "image/svg+xml", "application/atom+xml"] {
        assert!(is_mime_type(xml, MimeKind::Xml), "{xml}");
    }
    assert!(!is_mime_type("text/html", MimeKind::Xml));

    assert!(is_mime_type("text/plain", MimeKind::Text));
    assert!(is_mime_type("application/json", MimeKind::Text));
    assert!(!is_mime_type("image/png", MimeKind::Text));
}

#[test]
fn content_type_values_are_parsed() {
    let content_type = ContentType::parse("Text/HTML; Charset=\"UTF-8\"; foo=bar").expect("valid");
    assert_eq!(content_type.essence(), "text/html");
    assert_eq!(content_type.charset(), Some("UTF-8"));
    assert_eq!(content_type.parameter("FOO").as_deref(), Some("bar"));
    assert_eq!(content_type.parameter("missing"), None);
    assert_eq!(content_type.to_string(), "text/html;charset=UTF-8;foo=bar");

    let plain = ContentType::parse("text/plain").expect("valid");
    assert_eq!(plain.charset(), None);

    for invalid in ["", "text", "text/", "/html", "te xt/html", "text/html(comment)"] {
        assert_eq!(ContentType::parse(invalid), None, "{invalid:?}");
    }

    assert!(is_http_token("Content-Type"));
    assert!(is_http_token("x-custom_header.1"));
    assert!(!is_http_token(""));
    assert!(!is_http_token("bad header"));
    assert!(!is_http_token("a:b"));
}

#[test]
fn referrer_policies_are_parsed_and_applied() {
    assert_eq!(ReferrerPolicy::parse_header("no-referrer"), Some(ReferrerPolicy::NoReferrer));
    assert_eq!(ReferrerPolicy::parse_header("strict-origin-when-cross-origin"), Some(ReferrerPolicy::StrictOriginWhenCrossOrigin));
    // In a list the last known policy wins; unknown ones are ignored.
    assert_eq!(ReferrerPolicy::parse_header("no-referrer, unknown-policy, origin"), Some(ReferrerPolicy::Origin));
    assert_eq!(ReferrerPolicy::parse_header("unknown-policy"), None);

    let page = "https://example.com/private/page.html?id=7#section";
    // Same origin: the default policy sends the full URL, without the fragment.
    assert_eq!(
        ReferrerPolicy::StrictOriginWhenCrossOrigin.referrer_for("https://example.com/next", page).as_deref(),
        Some("https://example.com/private/page.html?id=7")
    );
    // Cross origin: only the origin.
    assert_eq!(
        ReferrerPolicy::StrictOriginWhenCrossOrigin.referrer_for("https://other.example/", page).as_deref(),
        Some("https://example.com/")
    );
    // Downgrade to http: nothing.
    assert_eq!(ReferrerPolicy::StrictOriginWhenCrossOrigin.referrer_for("http://other.example/", page), None);
    assert_eq!(ReferrerPolicy::NoReferrer.referrer_for("https://example.com/next", page), None);
    assert_eq!(ReferrerPolicy::Origin.referrer_for("https://example.com/next", page).as_deref(), Some("https://example.com/"));
    assert_eq!(ReferrerPolicy::SameOrigin.referrer_for("https://other.example/", page), None);
    assert_eq!(
        ReferrerPolicy::UnsafeUrl.referrer_for("http://other.example/", page).as_deref(),
        Some("https://example.com/private/page.html?id=7")
    );
}

#[test]
fn text_is_decoded_with_the_declared_or_default_encoding() {
    // The default encoding applies when nothing in the bytes says otherwise.
    let latin1 = decode(b"caf\xe9", TextKind::PlainText, "windows-1252");
    assert_eq!(latin1.text, "café");
    assert_eq!(latin1.encoding, "windows-1252");
    // No default (or an unknown label): windows-1252. XML starts from UTF-8 whatever the default.
    assert_eq!(decode(b"caf\xe9", TextKind::PlainText, "").encoding, "windows-1252");
    assert_eq!(decode(b"caf\xe9", TextKind::Css, "no-such-encoding").text, "café");
    assert_eq!(decode("café".as_bytes(), TextKind::Xml, "windows-1252").text, "café");

    // A byte order mark wins over the default, and is not part of the text.
    let utf8 = decode(b"\xef\xbb\xbfcaf\xc3\xa9", TextKind::PlainText, "windows-1252");
    assert_eq!((utf8.text.as_str(), utf8.encoding.as_str()), ("café", "UTF-8"));
    let utf16 = decode(b"\xff\xfeh\0i\0", TextKind::PlainText, "windows-1252");
    assert_eq!((utf16.text.as_str(), utf16.encoding.as_str()), ("hi", "UTF-16LE"));

    // A style sheet's @charset rule.
    let css = decode(b"@charset \"utf-8\";\np::before { content: \"\xc3\xa9\" }", TextKind::Css, "windows-1252");
    assert_eq!(css.encoding, "UTF-8");
    assert!(css.text.ends_with("content: \"é\" }"), "{:?}", css.text);

    // An XML declaration's encoding.
    let xml = decode(b"<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><a>\xe9</a>", TextKind::Xml, "");
    assert_eq!(xml.encoding, "windows-1252");
    assert!(xml.text.ends_with("<a>é</a>"), "{:?}", xml.text);

    // Invalid UTF-8 becomes U+FFFD.
    assert_eq!(decode(b"a\xffb", TextKind::PlainText, "utf-8").text, "a\u{fffd}b");
}

#[test]
fn calls_from_many_threads_are_served() {
    let handles: Vec<_> = (0..8)
        .map(|i| {
            std::thread::spawn(move || {
                let url = format!("https://host{i}.example.com/path");
                (origin(&url).serialization, is_same_site(&url, "https://example.com/"))
            })
        })
        .collect();
    for (i, handle) in handles.into_iter().enumerate() {
        let (serialization, same_site) = handle.join().expect("thread");
        assert_eq!(serialization, format!("https://host{i}.example.com"));
        assert!(same_site);
    }
}
