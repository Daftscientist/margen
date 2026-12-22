//! Many crates in one program: their Rust APIs used side by side, from the test harness's threads, all running their
//! native code on the one engine thread.
//!
//! Before the crates shared `margen_wtf::engine`, each of `cssparse`, `webnames`, `webdata`, `resload`, `textshape` and
//! `domtree` started a thread of its own and made it WebKit's main thread, so a program could use only one of them
//! (`domtree` stopped with a message when another had come first). These tests run in parallel, in whatever order the
//! harness picks, so any crate may be the first to start the engine.

mod common;

use std::sync::{Arc, Barrier, Mutex};
use std::thread::{self, ThreadId};

use common::{ahem_width, private_fonts, sample_pixel};
use domtree::Document;
use rendertree::stage::{RendererId, StageClient, StageKind, StageServices, Status};
use webnames::Namespace;

#[test]
fn every_crate_answers_in_one_program() {
    private_fonts();

    // Names, URLs and requests.
    assert_eq!(webnames::element(Namespace::Svg, "foreignObject").unwrap().local_name(), "foreignObject");
    let url = webdata::Url::parse_with_base("../a.png", "https://example.test/docs/page.html").unwrap();
    assert_eq!(url.as_str(), "https://example.test/a.png");
    assert_eq!(resload::Request::new(url.as_str()).url(), "https://example.test/a.png");

    // CSS.
    assert_eq!(cssparse::parse_value("margin", "1px  2px").as_deref(), Some("1px 2px"));
    let rules = cssparse::parse_stylesheet("@import 'x.css'; p.note > em { color: RED }");
    assert_eq!(rules.len(), 2);
    assert_eq!(rules[1].selector, "p.note > em");
    assert_eq!(rules[1].declarations, "color: red;");

    // Text: Ahem's glyphs are one em wide.
    assert!((ahem_width("Hello", 10.0) - 50.0).abs() < 0.01);

    // Images.
    assert_eq!(sample_pixel("rgba-2x2.png", 1, 0), (0, 255, 0, 128));

    // A DOM, parsed from markup and queried with a selector the CSS parser wrote. The parser makes SVG elements only once
    // svgdom's SVG namespace is registered with the DOM, as a program that parses SVG does first.
    svgdom::SVG_NAMESPACE.ensure();
    let document = Document::new("https://example.test/");
    markdom::parse_html_document(&document, "<!doctype html><p class=note>Hi <em>there</em></p><svg viewBox='0 0 10 20'></svg>").unwrap();
    let selector = cssparse::parse_selector_list("P.note > EM").unwrap();
    let em = document.node().query_selector(&selector).unwrap().expect("the parsed selector finds the element");
    assert_eq!(em.text_content(), "there");

    // The standalone tokenizer in the same program as the tree builder: both use HTMLParserOptions' default constructor, defined once.
    assert_eq!(htmlparse::tokenize("<b>x</b>").len(), 4, "start tag, text, end tag, end of file");

    // SVG elements, from the parser and from svgdom.
    let parsed_svg = document.node().query_selector("svg").unwrap().unwrap();
    assert_eq!(svgdom::kind(&parsed_svg), 2, "the parser made an <svg> element of the SVG namespace");
    assert_eq!(svgdom::view_box(&parsed_svg), Some([0.0, 0.0, 10.0, 20.0]));
    let made_svg = svgdom::create_svg_element(&document, "svg").unwrap();
    made_svg.set_attribute("viewBox", "0 0 100 50").unwrap();
    assert_eq!(svgdom::view_box(&made_svg), Some([0.0, 0.0, 100.0, 50.0]));

    // The render stage contract.
    let services = StageServices::new();
    assert_eq!(services.require(StageKind::Layout), Status::MissingLayout);
}

/// A layout client that records the thread each layout ran on.
struct RecordingLayout(Arc<Mutex<Vec<ThreadId>>>);

impl StageClient for RecordingLayout {
    fn layout(&self, _renderer: RendererId) {
        self.0.lock().unwrap().push(thread::current().id());
    }
}

#[test]
fn native_callbacks_run_on_the_engine_thread() {
    let engine_thread = margen_wtf::engine::run(|| thread::current().id());
    assert_ne!(engine_thread, thread::current().id());

    let ran_on = Arc::new(Mutex::new(Vec::new()));
    let services = StageServices::new();
    let renderer = rendertree::stage::Renderer::new();
    assert_eq!(services.attach_renderer(&renderer), Status::Ok);
    assert_eq!(services.install_layout(RecordingLayout(ran_on.clone())), Status::Ok);
    {
        let execution = services.execute(StageKind::Layout);
        assert_eq!(execution.status(), Status::Ok);
        assert_eq!(services.run_layout(&renderer), Status::Ok);
    }
    assert_eq!(*ran_on.lock().unwrap(), [engine_thread], "the client is called on the engine thread, inside the call");
}

#[test]
fn threads_use_the_crates_at_once() {
    private_fonts();
    const THREADS: usize = 8;
    let barrier = Arc::new(Barrier::new(THREADS));
    let workers: Vec<_> = (0..THREADS)
        .map(|index| {
            let barrier = barrier.clone();
            thread::spawn(move || {
                barrier.wait();
                let class = format!("c{index}");
                // Each thread builds its own document while the others parse, decode and measure.
                let document = Document::new("https://example.test/");
                markdom::parse_html_document(&document, &format!("<p class={class}>{}</p>", "x".repeat(index + 1))).unwrap();
                let selector = cssparse::parse_selector_list(&format!("p.{class}")).unwrap();
                let paragraph = document.node().query_selector(&selector).unwrap().unwrap();
                let text = paragraph.text_content();
                let width = ahem_width(&text, 4.0);
                let pixel = sample_pixel("rgba-2x2.png", 0, 1);
                let tag = webnames::tag("p").unwrap().name();
                (text.len(), width, pixel, tag)
            })
        })
        .collect();
    for (index, worker) in workers.into_iter().enumerate() {
        let (length, width, pixel, tag) = worker.join().unwrap();
        assert_eq!(length, index + 1);
        assert!((width - 4.0 * length as f32).abs() < 0.01, "thread {index}: {width}");
        assert_eq!(pixel, (0, 0, 255, 0));
        assert_eq!(tag, "p");
    }
}

#[test]
fn documents_move_between_threads() {
    let document = Document::new("https://example.test/");
    let body = document.create_element("div").unwrap();
    thread::spawn(move || {
        body.set_attribute("class", cssparse::parse_value("color", "BLUE").unwrap().as_str()).unwrap();
        assert_eq!(body.serialize_node(), "<div class=\"blue\"></div>");
    })
    .join()
    .unwrap();
}
