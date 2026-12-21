//! WPT's URL data through WebKit's URL parser (`webdata::Url`) and the `url` crate (`webleaf::url`).
//!
//! `webdata::Url` gives the URL's parts percent-decoded and `host` without the port, so these tests compare what every
//! WPT URL test finally depends on: whether the input parses, and the serialization (`href`) it parses to.

use serde_json::Value;

fn read_json(name: &str) -> Vec<Value> {
    let path = format!(
        "{}/../../support/webleaf/tests/data/wpt/{name}",
        env!("CARGO_MANIFEST_DIR")
    );
    let raw = std::fs::read_to_string(path).unwrap();
    // The data holds lone surrogate escapes (`\ud800`); in the web platform they become U+FFFD in a URL's input.
    let mut out = String::with_capacity(raw.len());
    let b = raw.as_bytes();
    let unit = |i: usize| -> Option<u32> {
        let h = raw.get(i + 2..i + 6)?;
        (b.get(i) == Some(&b'\\') && b.get(i + 1) == Some(&b'u'))
            .then(|| u32::from_str_radix(h, 16).ok())
            .flatten()
    };
    let mut i = 0;
    while i < raw.len() {
        if raw[i..].starts_with("\\\\") {
            out.push_str("\\\\");
            i += 2;
        } else if let Some(u) = unit(i) {
            let pair = (0xD800..0xDC00).contains(&u) && unit(i + 6).is_some_and(|l| (0xDC00..0xE000).contains(&l));
            if pair {
                out.push_str(&raw[i..i + 12]);
                i += 12;
            } else if (0xD800..0xE000).contains(&u) {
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
    serde_json::from_str::<Value>(&out).unwrap().as_array().unwrap().clone()
}

/// What each parser makes of `input` (relative to `base`): its serialization, or `None` if it is not a URL.
fn webkit(input: &str, base: Option<&str>) -> Option<String> {
    match base {
        None => webdata::Url::parse(input),
        Some(base) => webdata::Url::parse_with_base(input, base),
    }
    .map(|u| u.as_str().to_string())
}

fn rust(input: &str, base: Option<&str>) -> Option<String> {
    webleaf::url::Url::parse(input, base).ok().map(|u| u.href().to_string())
}

/// Count how many of `cases` (input, base, expected serialization or None) each parser gets right.
fn run(label: &str, cases: &[(String, Option<String>, Option<String>)]) -> (usize, usize, usize) {
    let (mut webkit_pass, mut rust_pass) = (0, 0);
    let (mut only_webkit, mut only_rust) = (vec![], vec![]);
    for (input, base, want) in cases {
        let w = webkit(input, base.as_deref()) == *want;
        let r = rust(input, base.as_deref()) == *want;
        webkit_pass += w as usize;
        rust_pass += r as usize;
        if w && !r {
            only_webkit.push(input.clone());
        }
        if r && !w {
            only_rust.push(input.clone());
        }
    }
    println!(
        "{label}: WebKit {webkit_pass}/{n}, url crate {rust_pass}/{n}; only WebKit {}, only url crate {}",
        only_webkit.len(),
        only_rust.len(),
        n = cases.len()
    );
    for i in only_rust.iter().take(10) {
        println!("  WebKit fails, url crate passes: {i:?}");
    }
    (webkit_pass, rust_pass, cases.len())
}

/// url/url-constructor: `new URL(input, base)` is a failure or has the expected `href`.
#[test]
fn constructor_href() {
    let cases: Vec<_> = read_json("urltestdata.json")
        .iter()
        .filter(|t| t.is_object())
        .map(|t| {
            let want = (t["failure"].as_bool() != Some(true)).then(|| t["href"].as_str().unwrap().to_string());
            (
                t["input"].as_str().unwrap().to_string(),
                t["base"].as_str().map(str::to_string),
                want,
            )
        })
        .collect();
    // WebKit's result is recorded in docs/cut/leaf-components.md; the test fails if it changes in either direction.
    assert_eq!(
        run("url-constructor (href)", &cases),
        (WEBKIT_CONSTRUCTOR, RUST_CONSTRUCTOR, 987)
    );
}

/// url/toascii and url/IdnaTestV2: `https://<input>/x` is a failure or has the host the data gives.
fn idna(name: &str) -> (usize, usize, usize) {
    let cases: Vec<_> = read_json(name)
        .iter()
        .filter(|t| t.is_object() && !t["input"].as_str().unwrap().is_empty())
        .map(|t| {
            let input = format!("https://{}/x", t["input"].as_str().unwrap());
            let want = t["output"].as_str().map(|host| format!("https://{host}/x"));
            (input, None, want)
        })
        .collect();
    run(name, &cases)
}

#[test]
fn toascii() {
    assert_eq!(idna("toascii.json"), (WEBKIT_TOASCII, RUST_TOASCII, 87));
}

#[test]
fn idna_test_v2() {
    assert_eq!(idna("IdnaTestV2.json"), (WEBKIT_IDNA, RUST_IDNA, 2675));
}

// The recorded results (docs/cut/leaf-components.md). WebKit's differ from Safari's on the international domain
// names because the engine here is built with ICU 74 (Unicode 15.1), where Safari's ICU is newer.
const WEBKIT_CONSTRUCTOR: usize = 987;
const RUST_CONSTRUCTOR: usize = 928;
const WEBKIT_TOASCII: usize = 82;
const RUST_TOASCII: usize = 80;
const WEBKIT_IDNA: usize = 2596;
const RUST_IDNA: usize = 1918;
