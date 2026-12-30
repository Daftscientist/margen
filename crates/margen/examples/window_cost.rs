//! What a window costs, with and without the Layout engine: `cargo run --release -p margen --example window_cost`.
//!
//! Each kind of window is measured in a process of its own, so that its memory is its own: the program runs itself once for
//! each. The page has 2,000 rows of text in boxes. Times are medians, in milliseconds; memory is the resident set in MiB
//! after everything was read (Linux only, 0 elsewhere).
//!
//! Everything is called on the document thread ([`Window::batch`]). A call from another thread also waits a few microseconds
//! for that thread, and with thousands of calls that would hide what the engines cost.

use std::process::Command;
use std::time::Instant;

use margen::cssom_view::{ElementCssomView, HtmlElementCssomView};
use margen::dom::Element;
use margen::html::HtmlElement;
use margen::{Engine, Window, WindowInit};

const ROWS: usize = 2000;
const CHANGES: usize = 200;

fn page() -> String {
    let mut html = String::from(
        "<!doctype html><style>body { margin: 8px } .row { padding: 2px; border: 1px solid } .row p { margin: 4px 0 } .wide { padding: 9px }</style>",
    );
    for i in 0..ROWS {
        html += &format!("<div class=row id=r{i}><b>Row {i}</b> <span>with some words in it</span><p>and a paragraph below them</p></div>");
    }
    html
}

fn window(engines: &[Engine]) -> Window {
    Window::new(WindowInit { html: Some(page()), width: 800, height: 600, engines: engines.to_vec(), ..Default::default() }).unwrap()
}

fn milliseconds(mut samples: Vec<f64>) -> f64 {
    samples.sort_by(f64::total_cmp);
    samples[samples.len() / 2] * 1000.0
}

/// The median time of `job`, run `times` times.
fn time(times: usize, mut job: impl FnMut(usize)) -> f64 {
    milliseconds(
        (0..times)
            .map(|i| {
                let start = Instant::now();
                job(i);
                start.elapsed().as_secs_f64()
            })
            .collect(),
    )
}

fn resident_mib() -> f64 {
    let status = std::fs::read_to_string("/proc/self/status").unwrap_or_default();
    let line = status.lines().find_map(|line| line.strip_prefix("VmRSS:"));
    line.and_then(|line| line.trim().split(' ').next()?.parse::<f64>().ok()).unwrap_or(0.0) / 1024.0
}

fn all(window: &Window, selector: &str) -> Vec<Element> {
    let list = window.document().query_selector_all(selector).unwrap();
    (0..list.length()).map(|i| Element::downcast(&list.item(i).unwrap().unwrap()).unwrap()).collect()
}

fn measure(kind: &str) {
    let engines: &[Engine] = match kind {
        "dom" => &[],
        "style" => &[Engine::Style],
        "layout" => &[Engine::Style, Engine::Layout],
        other => panic!("no window is called {other}"),
    };
    // The first window of a kind also starts its engines.
    drop(window(engines));
    println!("{kind}: make a window {:.2}", time(7, |_| drop(window(engines))));

    let first_color = |window: &Window| {
        let style = window.get_computed_style(&window.document().query_selector("#r1000 p").unwrap().unwrap(), None).unwrap();
        style.get_property_value("color").unwrap()
    };
    if !engines.is_empty() {
        println!("{kind}: make a window and read one color {:.2}", time(7, |_| drop(first_color(&window(engines)))));
        println!(
            "{kind}: make a window and read the color of every paragraph {:.2}",
            time(7, |_| {
                let window = window(engines);
                for p in all(&window, "p") {
                    window.get_computed_style(&p, None).unwrap().get_property_value("color").unwrap();
                }
            })
        );
        let kept = window(engines);
        let rows = all(&kept, ".row");
        println!(
            "{kind}: change a class and read a color {:.3}",
            time(CHANGES, |i| {
                rows[i * 7].set_attribute("class", "row wide").unwrap();
                first_color(&kept);
            })
        );
    }
    let kept = window(engines);
    let rows = all(&kept, ".row");
    let last = HtmlElement::downcast(rows.last().unwrap()).unwrap();
    if engines.iter().any(|engine| matches!(engine, Engine::Layout)) {
        println!("{kind}: make a window and read one position {:.2}", time(7, |_| {
            let window = window(engines);
            let row = HtmlElement::downcast(&window.document().query_selector("#r1000").unwrap().unwrap()).unwrap();
            assert!(row.offset_top().unwrap() > 0);
        }));
        assert!(last.offset_top().unwrap() > 0);
        println!("{kind}: change a class and read a position {:.3}", time(CHANGES, |i| {
            rows[i * 7].set_attribute("class", "row wide").unwrap();
            last.offset_top().unwrap();
        }));
        println!("{kind}: read every row's rectangle, nothing changed {:.3}", time(15, |_| {
            for row in &rows {
                row.get_bounding_client_rect().unwrap();
            }
        }));
    }
    println!("{kind}: memory {:.1} MiB", resident_mib());
}

fn main() {
    if let Some(kind) = std::env::args().nth(1) {
        // An empty window, only to get to the document thread. It also starts the engine.
        let empty = Window::new(WindowInit::default()).unwrap();
        return empty.batch(|_| measure(&kind)).unwrap();
    }
    for kind in ["dom", "style", "layout"] {
        assert!(Command::new(std::env::current_exe().unwrap()).arg(kind).status().unwrap().success(), "{kind}");
    }
}
