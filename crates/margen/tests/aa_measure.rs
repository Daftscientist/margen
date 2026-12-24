//! Throwaway: prints the cost of a window in the test log. Never committed.
#![allow(dead_code)]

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
    // The first window also starts the engine.
    drop(window(engines));
    println!("{kind}: make a window {:.2}", time(7, |_| drop(window(engines))));

    let first_color = |window: &Window| {
        let style = window.get_computed_style(&window.document().query_selector("#r1000 p").unwrap().unwrap(), None).unwrap();
        style.get_property_value("color").unwrap()
    };
    if engines.contains(&Engine::Style) {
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
    if engines.contains(&Engine::Layout) {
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


/// One kind of window, in a process of its own (`measured` starts it).
#[test]
fn child() {
    if let Ok(kind) = std::env::var("MEASURE_KIND") {
        measure(&kind);
    }
}

#[test]
fn measured() {
    let exe = std::env::current_exe().unwrap();
    let mut text = format!("{} is {} bytes\n", exe.display(), std::fs::metadata(&exe).unwrap().len());
    for _ in 0..3 {
        for kind in ["dom", "style", "layout"] {
            let out = Command::new(&exe).args(["--exact", "child", "--nocapture"]).env("MEASURE_KIND", kind).output().unwrap();
            let out = String::from_utf8_lossy(&out.stdout).into_owned();
            text += &out.lines().filter(|line| line.contains(kind) && line.contains(": ")).map(|line| format!("{line}\n")).collect::<String>();
        }
    }
    say(&format!("MEASURED\n{text}END\n"));
}

/// Not captured by the test harness, unlike print!.
fn say(text: &str) {
    use std::io::Write;
    std::io::stdout().write_all(text.as_bytes()).unwrap();
}

#[test]
fn every_difference() {
    use serde_json::{json, Value};
    let path = concat!(env!("CARGO_MANIFEST_DIR"), "/../../bindings/conformance/geometry.json");
    let spec: Value = serde_json::from_str(&std::fs::read_to_string(path).unwrap()).unwrap();
    let mut text = String::from("DIFFERENCES\n");
    for case in spec["cases"].as_array().unwrap() {
        if case.get("error").is_some() { continue; }
        let window = Window::new(WindowInit { html: Some(case["html"].as_str().unwrap().into()), width: case["width"].as_u64().unwrap() as u32,
            height: case["height"].as_u64().unwrap() as u32, engines: vec![Engine::Style, Engine::Layout], ..Default::default() }).unwrap();
        let document = window.document();
        let find = |s: &str| document.query_selector(s).unwrap().unwrap();
        for key in ["elements", "after"] {
            if key == "after" {
                let Some(change) = case.get("change") else { break };
                find(change["selector"].as_str().unwrap()).set_attribute(change["attribute"].as_str().unwrap(), change["value"].as_str().unwrap()).unwrap();
            }
            for want in case[key].as_array().unwrap() {
                let e = HtmlElement::downcast(&find(want["selector"].as_str().unwrap())).unwrap();
                let r = match e.get_bounding_client_rect() { Ok(r) => r, Err(error) => { text += &format!("{} {key}: {}\n", case["id"], error.message); break } };
                let have = json!({
                    "boundingClientRect": [r.x(), r.y(), r.width(), r.height()],
                    "offset": [e.offset_left().unwrap(), e.offset_top().unwrap(), e.offset_width().unwrap(), e.offset_height().unwrap()],
                    "client": [e.client_left().unwrap(), e.client_top().unwrap(), e.client_width().unwrap(), e.client_height().unwrap()],
                    "scroll": [e.scroll_left().unwrap(), e.scroll_top().unwrap(), e.scroll_width().unwrap(), e.scroll_height().unwrap()],
                });
                for (member, have) in have.as_object().unwrap() {
                    let floats = |v: &Value| v.as_array().unwrap().iter().map(|n| n.as_f64().unwrap()).collect::<Vec<_>>();
                    if floats(have) != floats(&want[member]) {
                        text += &format!("{} {key} {} {member}: want {} have {}\n", case["id"], want["selector"], want[member], have);
                    }
                }
            }
        }
    }
    say(&(text + "END\n"));
}
