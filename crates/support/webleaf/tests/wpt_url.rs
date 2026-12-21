//! The URL Standard's web-platform-tests data run against the `url` crate through `webleaf::url`.
//!
//! The data files are WPT's own (tests/data/wpt/, see PROVENANCE.md). Each test below counts exactly the checks the
//! corresponding WPT test makes, so the totals compare with a browser's subtest counts on wpt.fyi (docs/cut/leaf-components.md).
#![cfg(feature = "url")]

use serde_json::Value;
use webleaf::url::Url;

/// Read a WPT data file. The files are JavaScript-flavoured JSON that may contain lone surrogate escapes
/// (`\ud800`), which Rust strings cannot hold; as in the web platform, where a URL's input is a USVString, each
/// becomes U+FFFD.
fn read_json(name: &str) -> Value {
    let path = format!("{}/tests/data/wpt/{name}", env!("CARGO_MANIFEST_DIR"));
    let raw = std::fs::read_to_string(path).unwrap();
    let escape = |at: usize| -> Option<u32> {
        let hex = raw.get(at..at + 6)?;
        let hex = hex.strip_prefix("\\u")?;
        u32::from_str_radix(hex, 16).ok()
    };
    let (mut out, mut i) = (String::with_capacity(raw.len()), 0);
    while i < raw.len() {
        // A backslash escapes the next character, so `\\ud800` (an escaped backslash then text) is not an escape.
        if raw[i..].starts_with("\\\\") {
            out.push_str("\\\\");
            i += 2;
        } else if let Some(unit) = escape(i) {
            if (0xD800..0xDC00).contains(&unit) && escape(i + 6).is_some_and(|low| (0xDC00..0xE000).contains(&low)) {
                out.push_str(&raw[i..i + 12]);
                i += 12;
            } else if (0xD800..0xE000).contains(&unit) {
                out.push_str("\\ufffd");
                i += 6;
            } else {
                out.push_str(&raw[i..i + 6]);
                i += 6;
            }
        } else {
            let c = raw[i..].chars().next().unwrap();
            out.push(c);
            i += c.len_utf8();
        }
    }
    serde_json::from_str(&out).unwrap()
}

fn load(name: &str) -> Vec<Value> {
    read_json(name).as_array().unwrap().clone()
}

fn text<'a>(v: &'a Value, key: &str) -> &'a str {
    v[key].as_str().unwrap_or("")
}

/// url/url-constructor: `new URL(input, base)` and every attribute the test lists.
#[test]
fn url_constructor() {
    let (mut pass, mut total) = (0, 0);
    let mut failures = vec![];
    for t in load("urltestdata.json").iter().filter(|t| t.is_object()) {
        total += 1;
        let base = t["base"].as_str();
        let got = Url::parse(text(t, "input"), base);
        let ok = if t["failure"].as_bool() == Some(true) {
            got.is_err()
        } else {
            match &got {
                Ok(u) => {
                    u.href() == text(t, "href")
                        && u.protocol() == text(t, "protocol")
                        && u.username() == text(t, "username")
                        && u.password() == text(t, "password")
                        && u.host() == text(t, "host")
                        && u.hostname() == text(t, "hostname")
                        && u.port() == text(t, "port")
                        && u.pathname() == text(t, "pathname")
                        && u.search() == text(t, "search")
                        && u.hash() == text(t, "hash")
                        && t.get("origin").is_none_or(|o| u.origin() == o.as_str().unwrap_or(""))
                }
                Err(_) => false,
            }
        };
        if ok {
            pass += 1;
        } else {
            failures.push(format!("{:?} base {:?}", text(t, "input"), base));
        }
    }
    println!("url-constructor: {pass}/{total}");
    for f in &failures {
        println!("  FAIL {f}");
    }
    // The recorded result (docs/cut/leaf-components.md). The test fails on an improvement as well as on a
    // regression, so a new release of the crate is noticed and the record is updated.
    assert_eq!((pass, total), (928, 987));
}

/// url/toascii and url/IdnaTestV2: the host a URL gets from a domain name, through the constructor and (toascii only)
/// through assigning `host` and `hostname`.
fn idna(name: &str, setters: bool) -> (usize, usize) {
    let (mut pass, mut total) = (0, 0);
    for t in load(name).iter().filter(|t| t.is_object()) {
        let input = text(t, "input");
        if input.is_empty() {
            continue; // the WPT test skips it: "cannot test empty string input through new URL()"
        }
        let want = t["output"].as_str();
        let mut checks = vec![match Url::parse(&format!("https://{input}/x"), None) {
            Ok(u) => want.is_some_and(|w| {
                u.host() == w && u.hostname() == w && u.pathname() == "/x" && u.href() == format!("https://{w}/x")
            }),
            Err(_) => want.is_none(),
        }];
        if setters {
            for set in [Url::set_host, Url::set_hostname] {
                let mut u = Url::parse("https://x/x", None).unwrap();
                set(&mut u, input);
                // Assigning a host that does not convert leaves the old one in place.
                checks.push(u.hostname() == want.unwrap_or("x"));
            }
        }
        for ok in checks {
            total += 1;
            if ok {
                pass += 1;
            } else {
                println!("  FAIL {name} {input:?} -> {want:?}");
            }
        }
    }
    println!("{name}: {pass}/{total}");
    (pass, total)
}

#[test]
fn toascii() {
    assert_eq!(idna("toascii.json", true), (240, 261));
}

#[test]
fn idna_test_v2() {
    assert_eq!(idna("IdnaTestV2.json", false), (1918, 2675));
}

/// url/url-setters: assign to an attribute, then check the attributes the test lists.
#[test]
fn url_setters() {
    let all = read_json("setters_tests.json");
    let (mut pass, mut total) = (0, 0);
    for (attr, tests) in all.as_object().unwrap() {
        if attr == "comment" {
            continue;
        }
        for t in tests.as_array().unwrap() {
            total += 1;
            let mut u = match Url::parse(text(t, "href"), None) {
                Ok(u) => u,
                Err(_) => continue,
            };
            let v = text(t, "new_value");
            match attr.as_str() {
                "href" => {
                    let _ = u.set_href(v);
                }
                "protocol" => u.set_protocol(v),
                "username" => u.set_username(v),
                "password" => u.set_password(v),
                "host" => u.set_host(v),
                "hostname" => u.set_hostname(v),
                "port" => u.set_port(v),
                "pathname" => u.set_pathname(v),
                "search" => u.set_search(v),
                "hash" => u.set_hash(v),
                other => panic!("unknown setter {other}"),
            }
            let ok = t["expected"].as_object().unwrap().iter().all(|(k, want)| {
                let want = want.as_str().unwrap();
                match k.as_str() {
                    "href" => u.href() == want,
                    "protocol" => u.protocol() == want,
                    "username" => u.username() == want,
                    "password" => u.password() == want,
                    "host" => u.host() == want,
                    "hostname" => u.hostname() == want,
                    "port" => u.port() == want,
                    "pathname" => u.pathname() == want,
                    "search" => u.search() == want,
                    "hash" => u.hash() == want,
                    other => panic!("unknown attribute {other}"),
                }
            });
            if ok {
                pass += 1;
            } else {
                println!("  FAIL setter {attr} {:?} href {:?}", v, text(t, "href"));
            }
        }
    }
    println!("url-setters: {pass}/{total}");
    assert_eq!((pass, total), (263, 284));
}
