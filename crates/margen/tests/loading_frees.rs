//! A window that loaded its page lets go of all of it when it closes. Loading adds owners that a page without files does not
//! have (requests, images that wait for their events, fonts), and any of them could keep the document.
//!
//! One test in a program of its own, because the counters it reads count for the whole program.

use margen::cssom_view::ElementCssomView;
use margen::loader::{hook, Hook, Reply, Request, Response};
use margen::{Engine, Load, Window, WindowInit};
use margen_abi::testing;

use std::sync::Mutex;

const FONT: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/../../bindings/conformance/loading/page-font.ttf");
const SQUARE: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/../../bindings/conformance/loading/square.png");

/// Every page has a `<p>`; what stands beside it is what the page loads.
const PAGES: &[(&str, &str)] = &[
    ("nothing", ""),
    ("a title", "<title>A page</title>"),
    ("a sheet", "<link rel=stylesheet href=a.css>"),
    ("a sheet that fails", "<link rel=stylesheet href=missing.css>"),
    ("an @import", "<style>@import url(a.css);</style>"),
    ("an @import in a sheet", "<link rel=stylesheet href=import.css>"),
    ("a font", "<style>@font-face { font-family: Page; src: url(page.ttf) } p { font: 20px Page }</style>"),
    ("a font that fails", "<style>@font-face { font-family: Page; src: url(missing.ttf) } p { font: 20px Page }</style>"),
    ("an image", "<img src=a.png>"),
    ("an image that fails", "<img src=missing.png>"),
    ("an SVG image", "<img src=a.svg>"),
    ("a data: image", "<img src='data:image/svg+xml,<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"9\" height=\"9\"/>'>"),
    ("a <picture>", "<picture><source srcset=a.svg type=image/svg+xml><img src=a.png></picture>"),
    ("one image twice", "<img src=a.png><img src=a.png>"),
    ("a background", "<style>p { background: url(a.svg) }</style>"),
];

fn site() -> Load {
    Load::new(hook::from_fn(|request| {
        let name = request.url.rsplit('/').next().unwrap();
        Ok(match name {
            "a.css" => Response::ok("text/css", "p { width: 70px }"),
            "import.css" => Response::ok("text/css", "@import 'a.css';"),
            "page.ttf" => Response::ok("font/ttf", std::fs::read(FONT).unwrap()),
            "a.png" => Response::ok("image/png", std::fs::read(SQUARE).unwrap()),
            "a.svg" => Response::ok("image/svg+xml", "<svg xmlns='http://www.w3.org/2000/svg' width='6' height='3'/>"),
            _ => Response::with_status(404, ""),
        })
    }))
}

/// Keeps every reply, so that nothing is ever answered.
struct Silent(Mutex<Vec<Reply>>);

impl Hook for Silent {
    fn load(&self, _: Request, reply: Reply) {
        self.0.lock().unwrap().push(reply);
    }
}

fn live_after(html: &str, load: Load, wait: bool) -> i32 {
    let window = Window::new(WindowInit {
        html: Some(html.into()),
        base_url: Some("https://example.com/".into()),
        engines: vec![Engine::Style, Engine::Layout, Engine::Load(load)],
        ..Default::default()
    })
    .unwrap();
    if wait {
        window.loaded().unwrap();
        let paragraph = window.document().query_selector("p").unwrap().unwrap();
        paragraph.get_bounding_client_rect().unwrap();
    } else {
        window.poll_loaded().unwrap();
    }
    drop(window);
    testing::live_objects()
}

#[test]
fn a_closed_window_frees_the_page_it_loaded() {
    testing::enable();
    let mut kept = Vec::new();
    let mut before = 0;
    for (what, markup) in PAGES {
        let html = format!("<!doctype html>{markup}<p>x</p>");
        // The second window closes while its requests wait for an answer that never comes.
        let silent = Load::new(Silent(Mutex::default()));
        for (how, load, wait) in [("loaded", site(), true), ("closed while loading", silent, false)] {
            let now = live_after(&html, load, wait);
            if now != before {
                kept.push(format!("{what}, {how}: {} objects", now - before));
            }
            before = now;
        }
    }
    assert!(kept.is_empty(), "pages that outlive their window: {kept:#?}");
}
