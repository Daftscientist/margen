//! Every test here calls the engine's own C++ through the crate's C shim.

use resload::{
    decode_data_url, parse_integrity, sanitize_suggested_filename, CacheDirective, CachePolicy, ContentRange, FormData, FormEncoding, FormEntry,
    HashAlgorithm, IntegrityHash, Request, Response,
};

#[test]
fn requests_are_built_with_their_header_maps() {
    let mut request = Request::new("https://Example.com:443/a/../b?q=1#top");
    assert_eq!(request.url(), "https://example.com/b?q=1#top");
    assert_eq!(request.method(), "GET");
    assert_eq!(request.cache_policy(), CachePolicy::UseProtocolCachePolicy);
    assert_eq!(request.body(), None);
    assert!(request.headers().is_empty());

    // Header names match whatever their case; known names keep their canonical spelling and come first.
    request.set_header("x-trace-id", "abc");
    request.set_header("ACCEPT", "text/html");
    request.add_header("accept", "application/json");
    assert_eq!(request.header("Accept").as_deref(), Some("text/html, application/json"));
    assert_eq!(request.header("X-Trace-ID").as_deref(), Some("abc"));
    assert_eq!(request.header("X-Missing"), None);
    assert_eq!(
        request.headers(),
        vec![("Accept".to_owned(), "text/html, application/json".to_owned()), ("x-trace-id".to_owned(), "abc".to_owned())]
    );
    request.set_header("Accept", "*/*");
    assert_eq!(request.header("accept").as_deref(), Some("*/*"));
    request.remove_header("X-TRACE-ID");
    assert_eq!(request.header("x-trace-id"), None);

    // The headers the engine has accessors for.
    request.set_referrer("https://example.com/from");
    request.set_origin("https://example.com");
    request.set_content_type("application/json");
    request.set_user_agent("resload-test/1");
    assert_eq!(request.referrer(), "https://example.com/from");
    assert_eq!(request.header("Referer").as_deref(), Some("https://example.com/from"));
    assert_eq!(request.origin(), "https://example.com");
    assert_eq!(request.content_type(), "application/json");
    assert_eq!(request.header("User-Agent").as_deref(), Some("resload-test/1"));
    request.set_referrer("");
    assert_eq!(request.header("Referer"), None);

    request.set_method("PUT");
    request.set_url("https://example.com/c");
    request.set_cache_policy(CachePolicy::RefreshAnyCacheData);
    request.set_first_party_for_cookies("https://top.example/");
    assert_eq!((request.method().as_str(), request.url().as_str()), ("PUT", "https://example.com/c"));
    assert_eq!(request.cache_policy(), CachePolicy::RefreshAnyCacheData);
    assert_eq!(request.first_party_for_cookies(), "https://top.example/");
}

#[test]
fn conditional_requests_and_equality() {
    let mut request = Request::new("https://example.com/style.css");
    assert!(!request.is_conditional());
    request.set_header("If-None-Match", "\"v1\"");
    assert!(request.is_conditional());
    request.make_unconditional();
    assert!(!request.is_conditional());
    assert_eq!(request.header("If-None-Match"), None);

    let mut other = Request::new("https://example.com/style.css");
    assert!(request == other);
    other.set_header("Accept", "text/css");
    assert!(request != other);
    request.set_header("accept", "text/css");
    assert!(request == other);
}

#[test]
fn redirects_follow_the_fetch_rules() {
    let mut post = Request::new("https://example.com/form");
    post.set_method("POST");
    post.set_content_type("application/x-www-form-urlencoded");
    post.set_referrer("https://example.com/page");
    post.set_header("Authorization", "Basic dXNlcjpwYXNz");
    let body = FormData::from_bytes(b"a=1");
    post.set_body(Some(&body));
    assert_eq!(post.body().as_deref(), Some(&b"a=1"[..]));

    // 302 turns a POST into a GET without a body or body headers, at the Location resolved against the response.
    let mut found = Response::new("https://example.com/form", "text/html", Some(0), None);
    found.set_status(302, "Found");
    found.set_header("Location", "/done?x=1");
    assert!(found.is_redirection());
    let next = post.redirected(&found, true);
    assert_eq!(next.url(), "https://example.com/done?x=1");
    assert_eq!(next.method(), "GET");
    assert_eq!(next.body(), None);
    assert_eq!(next.header("Content-Type"), None);
    assert_eq!(next.header("Authorization"), None);
    assert_eq!(next.referrer(), "https://example.com/page");

    // 307 keeps the method and the body; a redirect from https to http drops the https referrer when asked.
    let mut temporary = Response::new("https://example.com/form", "text/html", Some(0), None);
    temporary.set_status(307, "Temporary Redirect");
    temporary.set_header("Location", "http://elsewhere.example/form");
    let next = post.redirected(&temporary, true);
    assert_eq!((next.url().as_str(), next.method().as_str()), ("http://elsewhere.example/form", "POST"));
    assert_eq!(next.body().as_deref(), Some(&b"a=1"[..]));
    assert_eq!(next.referrer(), "");
    assert_eq!(post.redirected(&temporary, false).referrer(), "https://example.com/page");
}

#[test]
fn responses_carry_status_type_and_headers() {
    let mut response = Response::new("https://example.com/report", "application/pdf", Some(1234), Some("utf-8"));
    assert_eq!(response.status(), 0);
    assert!(!response.is_successful());
    response.set_status(200, "OK");
    assert_eq!((response.status(), response.status_text().as_str()), (200, "OK"));
    assert!(response.is_successful());
    assert!(!response.is_redirection());
    assert_eq!(response.url(), "https://example.com/report");
    assert_eq!(response.mime_type(), "application/pdf");
    assert_eq!(response.text_encoding_name(), "utf-8");
    assert_eq!(response.expected_content_length(), Some(1234));
    assert_eq!(Response::new("https://example.com/", "text/html", None, None).expected_content_length(), None);

    response.set_header("content-disposition", "attachment; filename=\"Q3 report.pdf\"");
    response.add_header("Vary", "Accept");
    response.add_header("vary", "Accept-Language");
    assert!(response.is_attachment());
    assert_eq!(response.suggested_filename(), "Q3 report.pdf");
    assert_eq!(response.header("VARY").as_deref(), Some("Accept, Accept-Language"));
    assert_eq!(
        response.headers(),
        vec![
            ("Content-Disposition".to_owned(), "attachment; filename=\"Q3 report.pdf\"".to_owned()),
            ("Vary".to_owned(), "Accept, Accept-Language".to_owned()),
        ]
    );

    // A file name from a server never leaves the download directory.
    assert_eq!(sanitize_suggested_filename("../etc/pass:wd"), "etc_pass_wd");
    assert_eq!(sanitize_suggested_filename("report.pdf"), "report.pdf");
}

#[test]
fn cache_control_and_freshness() {
    let mut response = Response::new("https://example.com/app.js", "text/javascript", None, None);
    response.set_status(200, "OK");
    response.set_header("Cache-Control", "public, max-age=600, must-revalidate, immutable");
    assert_eq!(response.max_age(), Some(600.0));
    assert!(response.has_cache_directive(CacheDirective::Public));
    assert!(response.has_cache_directive(CacheDirective::MustRevalidate));
    assert!(response.has_cache_directive(CacheDirective::Immutable));
    assert!(!response.has_cache_directive(CacheDirective::NoStore));
    assert!(!response.has_cache_directive(CacheDirective::NoCache));
    assert_eq!(response.freshness_lifetime(0.0), 600.0);

    // Without max-age: Expires minus Date.
    let mut response = Response::new("https://example.com/a.css", "text/css", None, None);
    response.set_status(200, "OK");
    response.set_header("Date", "Wed, 21 Oct 2015 07:28:00 GMT");
    response.set_header("Expires", "Wed, 21 Oct 2015 08:28:00 GMT");
    assert_eq!(response.max_age(), None);
    assert_eq!(response.freshness_lifetime(0.0), 3600.0);

    // Without either: a tenth of the time since Last-Modified (the heuristic), and nothing for an invalid Expires.
    let mut response = Response::new("https://example.com/b.css", "text/css", None, None);
    response.set_status(200, "OK");
    response.set_header("Date", "Wed, 21 Oct 2015 07:28:00 GMT");
    response.set_header("Last-Modified", "Sun, 11 Oct 2015 07:28:00 GMT");
    assert_eq!(response.freshness_lifetime(0.0), 86400.0);
    response.set_header("Expires", "never");
    assert_eq!(response.freshness_lifetime(0.0), 0.0);

    // 301 is permanent; non-HTTP responses are never fresh by these rules.
    let mut moved = Response::new("https://example.com/old", "text/html", None, None);
    moved.set_status(301, "Moved Permanently");
    assert_eq!(moved.freshness_lifetime(0.0), 365.0 * 24.0 * 3600.0);
    let mut no_store = Response::new("https://example.com/c", "text/html", None, None);
    no_store.set_header("Cache-Control", "no-store, no-cache");
    assert!(no_store.has_cache_directive(CacheDirective::NoStore));
    assert!(no_store.has_cache_directive(CacheDirective::NoCache));
    assert_eq!(Response::new("file:///tmp/x", "text/html", None, None).freshness_lifetime(0.0), 0.0);
}

#[test]
fn vary_decides_which_requests_a_response_answers() {
    let mut original = Request::new("https://example.com/data");
    original.set_header("Accept-Language", "en");
    let mut response = Response::new("https://example.com/data", "application/json", None, None);
    response.set_status(200, "OK");
    response.set_header("Vary", "Accept-Language");
    assert_eq!(response.varying_request_headers(&original), Some(vec![("Accept-Language".to_owned(), "en".to_owned())]));

    let mut same = Request::new("https://example.com/data");
    same.set_header("accept-language", "en");
    let mut different = Request::new("https://example.com/data");
    different.set_header("Accept-Language", "fr");
    assert!(response.vary_matches(&original, &same));
    assert!(!response.vary_matches(&original, &different));

    response.set_header("Vary", "*");
    assert_eq!(response.varying_request_headers(&original), None);
    assert!(!response.vary_matches(&original, &same));
}

#[test]
fn form_data_is_encoded_as_forms_submit_it() {
    let entries = [FormEntry::text("q", "a b&c=d"), FormEntry::text("name", "café"), FormEntry::text("note", "one\ntwo")];

    let urlencoded = FormData::encode(&entries, "UTF-8", FormEncoding::UrlEncoded);
    assert_eq!(String::from_utf8(urlencoded.bytes()).unwrap(), "q=a+b%26c%3Dd&name=caf%C3%A9&note=one%0D%0Atwo");
    assert_eq!(urlencoded.boundary(), None);
    assert_eq!(urlencoded.len(), urlencoded.bytes().len() as u64);

    // The form's encoding applies; characters it cannot encode become numeric character references.
    let latin1 = FormData::encode(&[FormEntry::text("name", "café ☃")], "ISO-8859-1", FormEncoding::UrlEncoded);
    assert_eq!(String::from_utf8(latin1.bytes()).unwrap(), "name=caf%E9+%26%239731%3B");

    let plain = FormData::encode(&entries, "UTF-8", FormEncoding::TextPlain);
    assert_eq!(String::from_utf8(plain.bytes()).unwrap(), "q=a b&c=d\r\nname=café\r\nnote=one\r\ntwo\r\n");

    // A file entry outside multipart sends its name.
    let file = FormData::encode(&[FormEntry::file("upload", "notes.txt", "text/plain", None)], "UTF-8", FormEncoding::UrlEncoded);
    assert_eq!(file.bytes(), b"upload=notes.txt");
}

#[test]
fn multipart_form_data_has_a_boundary_and_file_parts() {
    let dir = std::env::temp_dir().join(format!("resload-test-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("notes.txt");
    std::fs::write(&path, b"hello world").unwrap();

    let entries = [
        FormEntry::text("title", "a \"quoted\"\nline"),
        FormEntry::file("upload", "notes.txt", "text/plain", Some(path.to_str().expect("a UTF-8 path"))),
        FormEntry::file("empty", "", "", None),
    ];
    let multipart = FormData::encode(&entries, "UTF-8", FormEncoding::MultiPart);
    let boundary = multipart.boundary().expect("multipart data has a boundary");
    assert!(boundary.starts_with("----WebKitFormBoundary"), "{boundary}");
    assert_eq!(boundary.len(), "----WebKitFormBoundary".len() + 16);

    let expected = format!(
        "--{b}\r\nContent-Disposition: form-data; name=\"title\"\r\n\r\na \"quoted\"\r\nline\r\n\
         --{b}\r\nContent-Disposition: form-data; name=\"upload\"; filename=\"notes.txt\"\r\nContent-Type: text/plain\r\n\r\n\r\n\
         --{b}\r\nContent-Disposition: form-data; name=\"empty\"; filename=\"\"\r\nContent-Type: application/octet-stream\r\n\r\n\r\n\
         --{b}--\r\n",
        b = boundary
    );
    // The file's contents are read when the request is sent: the bytes leave them out, the length counts them.
    assert_eq!(String::from_utf8(multipart.bytes()).unwrap(), expected);
    assert_eq!(multipart.len(), expected.len() as u64 + 11);

    // A second encoding gets a new boundary.
    assert_ne!(FormData::encode(&entries, "UTF-8", FormEncoding::MultiPart).boundary(), Some(boundary));
    std::fs::remove_dir_all(&dir).unwrap();
}

#[test]
fn integrity_metadata_is_parsed() {
    let digest = "47DEQpj8HBSa-_TImW-5JCeuQeRkm5NMpJWZG3hSuFU=";
    assert_eq!(
        parse_integrity(&format!("  sha256-{digest}?opt sha1-AAAA md5-BBBB sha512-z4PhNX7vuL3xVChQ1m2AB9Yg5AULVxXcg/SpIdNs6c5H0NE8XYXysP+DGNKHfuwvY7kxvUdBeoGlODJ6+SfaPg== ")),
        Some(vec![
            IntegrityHash { algorithm: HashAlgorithm::Sha256, digest: digest.to_owned() },
            IntegrityHash {
                algorithm: HashAlgorithm::Sha512,
                digest: "z4PhNX7vuL3xVChQ1m2AB9Yg5AULVxXcg/SpIdNs6c5H0NE8XYXysP+DGNKHfuwvY7kxvUdBeoGlODJ6+SfaPg==".to_owned()
            },
        ])
    );
    assert_eq!(parse_integrity("sha384-abc"), Some(vec![IntegrityHash { algorithm: HashAlgorithm::Sha384, digest: "abc".to_owned() }]));
    // Tokens without a supported algorithm leave an empty set (nothing matches); no tokens at all leave no metadata.
    assert_eq!(parse_integrity("md5-abc"), Some(vec![]));
    assert_eq!(parse_integrity(""), None);
    assert_eq!(parse_integrity("   "), None);
}

#[test]
fn data_urls_are_decoded() {
    let decoded = decode_data_url("data:text/plain;charset=utf-8;base64,SGVsbG8sIFdvcmxkIQ==").expect("valid");
    assert_eq!(decoded.body, b"Hello, World!");
    assert_eq!(decoded.mime_type, "text/plain");
    assert_eq!(decoded.charset, "utf-8");
    assert_eq!(decoded.content_type, "text/plain;charset=utf-8");

    let decoded = decode_data_url("data:,A%20brief%20note").expect("valid");
    assert_eq!(decoded.body, b"A brief note");
    assert_eq!((decoded.mime_type.as_str(), decoded.charset.as_str()), ("text/plain", "US-ASCII"));
    assert_eq!(decoded.content_type, "text/plain;charset=US-ASCII");

    let decoded = decode_data_url("data:image/svg+xml,<svg/>").expect("valid");
    assert_eq!((decoded.mime_type.as_str(), decoded.body.as_slice()), ("image/svg+xml", &b"<svg/>"[..]));

    assert_eq!(decode_data_url("data:text/plain;base64,%%%"), None);
    assert_eq!(decode_data_url("data:text/plain"), None);
}

#[test]
fn content_ranges_are_parsed() {
    assert_eq!(ContentRange::parse("bytes 0-499/1234"), Some(ContentRange { first: 0, last: 499, instance_length: Some(1234) }));
    assert_eq!(ContentRange::parse("bytes 500-999/*"), Some(ContentRange { first: 500, last: 999, instance_length: None }));
    assert_eq!(ContentRange::parse("bytes 500-400/1234"), None);
    assert_eq!(ContentRange::parse("bytes 0-1234/1234"), None);
    assert_eq!(ContentRange::parse("items 0-1/2"), None);

    let mut partial = Response::new("https://example.com/video", "video/mp4", Some(500), None);
    partial.set_status(206, "Partial Content");
    partial.set_header("Content-Range", "bytes 0-499/1234");
    assert_eq!(partial.content_range(), Some(ContentRange { first: 0, last: 499, instance_length: Some(1234) }));
}
