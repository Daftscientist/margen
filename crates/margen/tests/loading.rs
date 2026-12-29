//! The Load engine in a window: a page asks the program's hook for its style sheets, fonts and images, layout follows
//! what arrives, and no hook, however it behaves, stops the engine or the program.
//!
//! The first two tests load the page in bindings/conformance/loading, which C, C++, Python and Bun load too.

use std::collections::BTreeMap;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering::SeqCst};
use std::sync::{mpsc, Arc, Mutex, OnceLock, Weak};
use std::thread::{self, ThreadId};
use std::time::{Duration, Instant};

use margen::cssom::{CssStyleSheet, DocumentCssom};
use margen::cssom_view::ElementCssomView;
use margen::dom::{Document, Element, EventListener, EventTarget};
use margen::html::{DocumentHtml, HtmlImageElement};
use margen::loader::{hook, ErrorKind, Hook, Kind, Limits, LoadError, LoadResult, Mode, Recording, Reply, Request, Response};
use margen::{Engine, Load, Window, WindowInit};
use serde_json::Value as Json;

const URL: &str = "https://example.com/";

fn window(html: &str, load: Load) -> Window {
    Window::new(WindowInit {
        html: Some(html.into()),
        base_url: Some(URL.into()),
        width: 800,
        height: 600,
        engines: vec![Engine::Style, Engine::Layout, Engine::Load(load)],
        ..Default::default()
    })
    .unwrap()
}

fn from_fn(function: impl Fn(&Request) -> LoadResult + Send + Sync + 'static) -> Load {
    Load::new(hook::from_fn(function))
}

fn css(text: &str) -> LoadResult {
    Ok(Response::ok("text/css", text))
}

fn element(document: &Document, selector: &str) -> Element {
    document.query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn rect(window: &Window, selector: &str) -> [f64; 4] {
    let r = element(&window.document(), selector).get_bounding_client_rect().unwrap();
    [r.x(), r.y(), r.width(), r.height()]
}

fn width(window: &Window, selector: &str) -> f64 {
    rect(window, selector)[2]
}

fn ready_state(window: &Window) -> &'static str {
    window.document().get_ready_state().as_str()
}

/// Notes each `type_` event that reaches `target` on the way down, with the tag name of the element it is for.
fn listen(target: &EventTarget, type_: &str, heard: &Arc<Mutex<Vec<String>>>) {
    let heard = heard.clone();
    let listener = EventListener::new(move |event| {
        let target = event.get_target().unwrap();
        let name = Element::downcast(&target).map_or("the document".to_owned(), |element| element.tag_name());
        heard.lock().unwrap().push(format!("{} {name}", event.type_()));
    });
    target.add_event_listener(type_, Some(&listener), Some(&margen::dom::AddEventListenerOptionsOrBool::Bool(true))).unwrap();
}

// ---- The page every language loads ------------------------------------------------------------------------------

fn site() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../bindings/conformance/loading")
}

fn expected() -> Json {
    serde_json::from_str(&std::fs::read_to_string(site().join("expected.json")).unwrap()).unwrap()
}

/// Answers with the files of the site, and notes what was asked.
fn site_hook(asked: Arc<Mutex<Vec<String>>>) -> hook::FnHook<impl Fn(&Request) -> LoadResult + Send + Sync> {
    let types = expected()["types"].clone();
    hook::from_fn(move |request: &Request| {
        let name = request.url.strip_prefix(URL).unwrap().to_owned();
        asked.lock().unwrap().push(name.clone());
        let extension = name.rsplit('.').next().unwrap();
        Ok(match std::fs::read(site().join(&name)) {
            Ok(body) => Response::ok(types[extension].as_str().unwrap(), body),
            Err(_) => Response::with_status(404, "not found"),
        })
    })
}

/// Every number the page is compared by.
fn measured(window: &Window) -> BTreeMap<String, Vec<f64>> {
    let expected = expected();
    let mut found = BTreeMap::new();
    for selector in expected["boundingClientRect"].as_object().unwrap().keys() {
        found.insert(format!("boundingClientRect {selector}"), rect(window, selector).to_vec());
    }
    for selector in expected["natural"].as_object().unwrap().keys() {
        let image = HtmlImageElement::downcast(&element(&window.document(), selector)).unwrap();
        found.insert(format!("natural {selector}"), vec![image.natural_width().into(), image.natural_height().into()]);
    }
    found
}

fn wanted() -> BTreeMap<String, Vec<f64>> {
    let expected = expected();
    let mut wanted = BTreeMap::new();
    for member in ["boundingClientRect", "natural"] {
        for (selector, numbers) in expected[member].as_object().unwrap() {
            let numbers = numbers.as_array().unwrap().iter().map(|n| n.as_f64().unwrap()).collect();
            wanted.insert(format!("{member} {selector}"), numbers);
        }
    }
    wanted
}

fn strings(value: &Json) -> Vec<String> {
    value.as_array().unwrap().iter().map(|s| s.as_str().unwrap().to_owned()).collect()
}

#[test]
fn a_page_loads_its_sheets_imports_fonts_and_images() {
    let expected = expected();
    let asked = Arc::new(Mutex::new(Vec::new()));
    let html = std::fs::read_to_string(site().join("index.html")).unwrap();
    let window = window(&html, Load::new(site_hook(asked.clone())));
    assert_eq!(ready_state(&window), "interactive", "the page is parsed and its parts are not there yet");
    assert!(asked.lock().unwrap().is_empty(), "making the window calls no hook");

    let heard = Arc::new(Mutex::new(Vec::new()));
    let document = window.document();
    listen(&document, "load", &heard);
    listen(&document, "error", &heard);
    listen(&document, "readystatechange", &heard);
    listen(&window.event_target(), "load", &heard);
    window.loaded().unwrap();

    assert_eq!(ready_state(&window), "complete");
    let mut asked = asked.lock().unwrap().clone();
    asked.sort();
    assert_eq!(asked, strings(&expected["requests"]), "each part is asked for once");
    assert_eq!(measured(&window), wanted());

    let heard = heard.lock().unwrap().clone();
    let count = |event: &str| heard.iter().filter(|h| *h == event).count();
    for type_ in ["load", "error"] {
        for tag in ["LINK", "IMG"] {
            let wanted = strings(&expected["events"][type_]).iter().filter(|t| *t == tag).count();
            assert_eq!(count(&format!("{type_} {tag}")), wanted, "{type_} events of {tag} elements: {heard:?}");
        }
    }
    let end: Vec<_> = heard.iter().rev().take(2).rev().map(String::as_str).collect();
    assert_eq!(end, ["readystatechange the document", "load the document"], "the page's own load event is the last");
}

#[test]
fn a_recorded_page_replays_with_the_same_layout() {
    let html = std::fs::read_to_string(site().join("index.html")).unwrap();
    let recording = Recording::new();
    let recorder = margen::loader::Controls::new(site_hook(Default::default())).record(&recording);
    let first = window(&html, Load::new(recorder));
    first.loaded().unwrap();

    // Through bytes, as a program that keeps the recording in a file has them. The replay touches no file of the site.
    let kept = Recording::from_bytes(&recording.to_bytes()).unwrap();
    let second = window(&html, Load::new(kept.replay()));
    second.loaded().unwrap();
    assert_eq!(measured(&second), measured(&first));
    assert_eq!(measured(&second), wanted());
}

// ---- Which thread, and calling the window from the hook ---------------------------------------------------------

#[test]
fn the_hook_runs_on_the_thread_that_waits_and_may_use_the_window() {
    let shared = Arc::new(OnceLock::<Window>::new());
    let ran_on = Arc::new(Mutex::new(Vec::<ThreadId>::new()));
    let load = {
        let (shared, ran_on) = (shared.clone(), ran_on.clone());
        from_fn(move |request| {
            ran_on.lock().unwrap().push(thread::current().id());
            let document = shared.get().unwrap().document();
            // Reads and changes the page that is waiting for this answer, with a style and a layout on the way.
            element(&document, "p").set_attribute("data-asked", &request.url).unwrap();
            let height = element(&document, "p").get_bounding_client_rect().unwrap().height();
            css(&format!("p {{ height: {}px }}", height + 10.0))
        })
    };
    let window = window("<!doctype html><link rel=stylesheet href=a.css><p style='line-height: 20px'>x</p>", load);
    shared.set(window.clone()).ok().unwrap();
    window.loaded().unwrap();
    assert_eq!(rect(&window, "p")[3], 30.0);
    assert_eq!(element(&window.document(), "p").get_attribute("data-asked").unwrap().as_deref(), Some("https://example.com/a.css"));
    assert_eq!(*ran_on.lock().unwrap(), [thread::current().id()], "the hook ran on this thread, not on the engine's");
}

#[test]
fn a_page_cannot_be_waited_for_inside_a_batch() {
    let window = window("<!doctype html><link rel=stylesheet href=a.css><p>x</p>", from_fn(|_| css("p { width: 70px }")));
    // A batch keeps the engine busy, so a hook that needs it from another thread would never answer.
    let (waited, polled) = window.batch(|_| (window.loaded(), window.poll_loaded())).unwrap();
    assert_eq!(waited.unwrap_err().name, "InvalidStateError");
    assert!(polled.unwrap_err().message.contains("inside a batch"));
    window.loaded().unwrap();
    assert_eq!(width(&window, "p"), 70.0);
}

#[test]
fn an_answer_may_come_later_from_another_thread_that_uses_the_window() {
    struct Pool(mpsc::Sender<(Request, Reply)>);
    impl Hook for Pool {
        fn load(&self, request: Request, reply: Reply) {
            self.0.send((request, reply)).unwrap();
        }
    }
    let (requests, queue) = mpsc::channel::<(Request, Reply)>();
    let window = window("<!doctype html><link rel=stylesheet href=a.css><p>x</p>", Load::new(Pool(requests)));
    let for_worker = window.clone();
    let worker = thread::spawn(move || {
        let (_, reply) = queue.recv().unwrap();
        thread::sleep(Duration::from_millis(30));
        // The engine is free while the page waits.
        assert_eq!(for_worker.document().query_selector_all("p").unwrap().length(), 1);
        reply.send(css("p { width: 90px }"));
    });
    window.loaded().unwrap();
    worker.join().unwrap();
    assert_eq!(width(&window, "p"), 90.0);
}

#[test]
fn several_threads_may_wait_for_one_page() {
    let calls = Arc::new(AtomicUsize::new(0));
    let counted = calls.clone();
    let window = window(
        "<!doctype html><link rel=stylesheet href=a.css><p>x</p>",
        from_fn(move |_| {
            counted.fetch_add(1, SeqCst);
            thread::sleep(Duration::from_millis(20));
            css("p { width: 50px }")
        }),
    );
    thread::scope(|scope| {
        for _ in 0..4 {
            scope.spawn(|| {
                window.loaded().unwrap();
                assert_eq!(width(&window, "p"), 50.0);
            });
        }
    });
    assert_eq!(calls.load(SeqCst), 1);
}

/// The first thread is inside a slow hook call while a second request waits for it. The other threads have nothing to give the
/// hook, so one that waits sleeps, and one that polls returns at once.
#[test]
fn a_thread_that_comes_during_a_slow_hook_call_neither_spins_nor_blocks() {
    let (entered, inside) = mpsc::channel();
    let (go_on, wait) = mpsc::channel::<()>();
    let (entered, wait) = (Mutex::new(entered), Mutex::new(wait));
    let window = window(
        "<!doctype html><link rel=stylesheet href=a.css><link rel=stylesheet href=b.css><p>x</p>",
        from_fn(move |request| {
            if request.url.ends_with("a.css") {
                entered.lock().unwrap().send(()).unwrap();
                wait.lock().unwrap().recv().unwrap();
                return css("p { width: 50px }");
            }
            css("p { height: 30px }")
        }),
    );
    thread::scope(|scope| {
        // Dropped when this closure ends, also by a failed assertion: the hook then stops waiting.
        let go_on = go_on;
        scope.spawn(|| window.loaded().unwrap());
        inside.recv().unwrap();
        // Returns although the hook call does not end before the line after it.
        assert!(!window.poll_loaded().unwrap());

        let (loaded, waited) = mpsc::channel();
        let page = &window;
        scope.spawn(move || {
            let before = thread_time();
            page.loaded().unwrap();
            loaded.send(thread_time() - before).unwrap();
        });
        assert!(waited.recv_timeout(Duration::from_millis(500)).is_err(), "the page is not loaded before the hook answers");
        go_on.send(()).unwrap();
        let busy = waited.recv_timeout(Duration::from_secs(20)).unwrap();
        assert!(busy < Duration::from_millis(100), "the thread that waited was busy for {busy:?}");
    });
    assert_eq!(rect(&window, "p")[2..], [50.0, 30.0]);
}

/// The processor time this thread has used.
fn thread_time() -> Duration {
    // Fields 14 and 15 of proc_pid_stat(5), in hundredths of a second; the name before them, in brackets, may contain spaces.
    // Elsewhere than on Linux the time is not known, and the test above only shows that nothing blocks.
    let Ok(stat) = std::fs::read_to_string("/proc/thread-self/stat") else { return Duration::ZERO };
    let ticks: u64 = stat.rsplit_once(')').unwrap().1.split_whitespace().skip(11).take(2).map(|field| field.parse::<u64>().unwrap()).sum();
    Duration::from_millis(ticks * 10)
}

#[test]
fn a_program_with_an_event_loop_polls() {
    let (requests, queue) = mpsc::channel::<Reply>();
    struct Later(Mutex<mpsc::Sender<Reply>>);
    impl Hook for Later {
        fn load(&self, _: Request, reply: Reply) {
            self.0.lock().unwrap().send(reply).unwrap();
        }
    }
    let window = window("<!doctype html><link rel=stylesheet href=a.css><p>x</p>", Load::new(Later(Mutex::new(requests))));
    assert!(!window.poll_loaded().unwrap());
    let reply = queue.try_recv().expect("the hook has the request");
    assert!(!window.poll_loaded().unwrap(), "nothing was answered");
    reply.send(css("p { width: 60px }"));
    assert!(window.poll_loaded().unwrap());
    assert_eq!(ready_state(&window), "complete");
    assert_eq!(width(&window, "p"), 60.0);
}

// ---- Hooks that misbehave ---------------------------------------------------------------------------------------

#[test]
fn a_hook_that_never_answers_ends_at_the_time_limit() {
    struct Silent(Mutex<Vec<Reply>>);
    impl Hook for Silent {
        fn load(&self, _: Request, reply: Reply) {
            self.0.lock().unwrap().push(reply); // kept, never answered
        }
    }
    let limits = Limits { request_timeout: Some(Duration::from_millis(150)), ..Limits::safe_defaults() };
    let window = window("<!doctype html><link rel=stylesheet href=a.css><p style='width: 40px'>x</p>", Load::new(Silent(Mutex::default())).limits(limits));
    let heard = Arc::new(Mutex::new(Vec::new()));
    listen(&window.document(), "error", &heard);
    let start = Instant::now();
    window.loaded().unwrap();
    assert!(start.elapsed() >= Duration::from_millis(140), "{:?}", start.elapsed());
    assert_eq!(*heard.lock().unwrap(), ["error LINK"]);
    assert_eq!(ready_state(&window), "complete");
    assert_eq!(width(&window, "p"), 40.0, "the page is there without the sheet");
}

#[test]
fn a_hook_that_drops_its_request_fails_it() {
    struct Forgetful;
    impl Hook for Forgetful {
        fn load(&self, _: Request, _: Reply) {}
    }
    let window = window("<!doctype html><img src=a.png>", Load::new(Forgetful));
    let heard = Arc::new(Mutex::new(Vec::new()));
    listen(&window.document(), "error", &heard);
    window.loaded().unwrap();
    assert_eq!(*heard.lock().unwrap(), ["error IMG"]);
}

#[test]
fn a_page_that_keeps_asking_ends_with_a_timeout_error() {
    let limits = Limits { page_timeout: Some(Duration::from_millis(100)), requests: None, ..Limits::safe_defaults() };
    let shared = Arc::new(OnceLock::<Window>::new());
    let window = window("<!doctype html><img src=0.png>", from_fn(|_| Err(LoadError::new(ErrorKind::Network, "unplugged"))).limits(limits));
    shared.set(window.clone()).ok().unwrap();
    let tries = Arc::new(AtomicUsize::new(0));
    let (page, tried) = (shared.clone(), tries.clone());
    let again = EventListener::new(move |_| {
        // As a page whose script tries another address each time.
        let n = tried.fetch_add(1, SeqCst) + 1;
        element(&page.get().unwrap().document(), "img").set_attribute("src", &format!("{n}.png")).unwrap();
    });
    let image = element(&window.document(), "img");
    image.add_event_listener("error", Some(&again), None).unwrap();
    let error = window.loaded().unwrap_err();
    assert_eq!(error.name, "TimeoutError", "{error:?}");
    assert!(tries.load(SeqCst) > 1);
    // The window goes on: without the listener the page finishes.
    image.remove_event_listener("error", Some(&again), None).unwrap();
    window.loaded().unwrap();
    assert_eq!(ready_state(&window), "complete");
}

#[test]
fn a_hook_that_panics_panics_the_caller_and_the_window_goes_on() {
    let calls = Arc::new(AtomicUsize::new(0));
    let window = window(
        "<!doctype html><link rel=stylesheet href=a.css><link rel=stylesheet href=b.css><p>x</p>",
        from_fn(move |_| {
            assert!(calls.fetch_add(1, SeqCst) > 0, "the first request goes wrong");
            css("p { width: 30px }")
        }),
    );
    let panicked = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| window.loaded())).unwrap_err();
    assert!(panicked.downcast_ref::<&str>().unwrap().contains("goes wrong"));
    window.loaded().unwrap();
    assert_eq!(width(&window, "p"), 30.0, "the other sheet is applied");
}

#[test]
fn a_hook_or_a_listener_that_waits_for_the_page_is_told_not_to() {
    let shared = Arc::new(OnceLock::<Window>::new());
    let errors = Arc::new(Mutex::new(Vec::new()));
    let load = {
        let (shared, errors) = (shared.clone(), errors.clone());
        from_fn(move |_| {
            errors.lock().unwrap().push(shared.get().unwrap().loaded().unwrap_err());
            css("p { width: 30px }")
        })
    };
    let window = window("<!doctype html><link rel=stylesheet href=a.css><p>x</p>", load);
    shared.set(window.clone()).ok().unwrap();
    let (page, sink) = (shared.clone(), errors.clone());
    let listener = EventListener::new(move |_| sink.lock().unwrap().push(page.get().unwrap().loaded().unwrap_err()));
    element(&window.document(), "link").add_event_listener("load", Some(&listener), None).unwrap();
    window.loaded().unwrap();
    let errors = errors.lock().unwrap();
    assert_eq!(errors.len(), 2);
    assert!(errors.iter().all(|error| error.name == "InvalidStateError"), "{errors:?}");
    assert!(errors[0].message.contains("answer the request first") && errors[1].message.contains("after the event"), "{errors:?}");
    assert_eq!(width(&window, "p"), 30.0);
}

#[test]
fn a_hook_may_outlive_its_window_and_answer_then() {
    struct Keeps(Arc<Mutex<Vec<Reply>>>, #[allow(dead_code)] Arc<()>);
    impl Hook for Keeps {
        fn load(&self, _: Request, reply: Reply) {
            self.0.lock().unwrap().push(reply);
        }
    }
    let replies = Arc::new(Mutex::new(Vec::new()));
    let witness = Arc::new(());
    let gone: Weak<()> = Arc::downgrade(&witness);
    let window = window("<!doctype html><link rel=stylesheet href=a.css><img src=b.png><p style='width: 20px'>x</p>", Load::new(Keeps(replies.clone(), witness)));
    assert!(!window.poll_loaded().unwrap());
    let document = window.document();
    let heard = Arc::new(Mutex::new(Vec::new()));
    listen(&document, "error", &heard);
    drop(window);
    assert!(gone.upgrade().is_none(), "the window let go of the hook");
    for reply in replies.lock().unwrap().drain(..) {
        assert!(!reply.is_wanted());
        reply.send(css("p { width: 99px }"));
    }
    // The document lives on, asks for nothing, and hears nothing.
    let image = document.create_element("img", None).unwrap();
    image.set_attribute("src", "c.png").unwrap();
    document.body().unwrap().append_child(&image).unwrap();
    assert_eq!(element(&document, "p").get_bounding_client_rect().unwrap().width(), 20.0);
    assert!(heard.lock().unwrap().is_empty());
}

#[test]
fn a_window_dropped_by_its_own_listener_ends_quietly() {
    let shared = Arc::new(Mutex::new(None::<Window>));
    let window = window("<!doctype html><link rel=stylesheet href=a.css><img src=b.png>", from_fn(|_| css("p {}")));
    *shared.lock().unwrap() = Some(window.clone());
    let page = shared.clone();
    let listener = EventListener::new(move |_| drop(page.lock().unwrap().take()));
    window.document().add_event_listener("readystatechange", Some(&listener), None).unwrap();
    window.loaded().unwrap();
    assert!(shared.lock().unwrap().is_none());
}

// ---- Limits, CORS and the Content-Security-Policy ---------------------------------------------------------------

#[test]
fn the_limits_bound_what_a_page_may_load() {
    let served = Arc::new(AtomicUsize::new(0));
    let counted = served.clone();
    let limits = Limits { requests: Some(2), response_bytes: Some(100), ..Limits::safe_defaults() };
    let window = window(
        "<!doctype html><link rel=stylesheet href=big.css><link rel=stylesheet href=a.css><link rel=stylesheet href=b.css><p>x</p>",
        from_fn(move |request| {
            counted.fetch_add(1, SeqCst);
            if request.url.ends_with("big.css") { css(&format!("p {{ width: 11px }} /* {} */", "x".repeat(200))) } else { css("p { height: 22px }") }
        })
        .limits(limits),
    );
    let heard = Arc::new(Mutex::new(Vec::new()));
    listen(&window.document(), "error", &heard);
    window.loaded().unwrap();
    assert_eq!(served.load(SeqCst), 2, "the third request never reaches the hook");
    assert_eq!(*heard.lock().unwrap(), ["error LINK", "error LINK"]);
    assert_eq!(rect(&window, "p")[2..], [784.0, 22.0], "the sheet over the limit is not applied");
}

#[test]
fn redirects_are_followed_and_bounded() {
    let window = window(
        "<!doctype html><link rel=stylesheet href=a.css><link rel=stylesheet href=loop.css><p>x</p>",
        from_fn(|request| match request.url.strip_prefix(URL).unwrap() {
            "a.css" => Ok(Response::redirect(302, "b.css")),
            "b.css" => css("p { width: 33px }"),
            _ => Ok(Response::redirect(302, "loop.css")),
        }),
    );
    window.loaded().unwrap();
    assert_eq!(width(&window, "p"), 33.0);
}

#[test]
fn a_font_from_another_origin_needs_its_permission() {
    let page = "<!doctype html><style>@font-face { font-family: Page; src: url(https://fonts.example/f.ttf) } span { font: 20px/1 Page }</style><span>XXXX</span>";
    let serve = |allow: bool| {
        from_fn(move |request| {
            assert_eq!((request.kind, request.mode), (Kind::Font, Mode::Cors));
            assert_eq!(request.header("Origin"), Some("https://example.com"));
            let mut response = Response::ok("font/ttf", std::fs::read(site().join("page-font.ttf")).unwrap());
            if allow {
                response.set_header("Access-Control-Allow-Origin", "*");
            }
            Ok(response)
        })
    };
    let refused = window(page, serve(false));
    refused.loaded().unwrap();
    assert_ne!(width(&refused, "span"), 80.0);
    let allowed = window(page, serve(true));
    allowed.loaded().unwrap();
    assert_eq!(width(&allowed, "span"), 80.0);
    // The engine asks as a browser does, and a program may say that it does not care.
    let unchecked = window(
        page,
        from_fn(|_| Ok(Response::ok("font/ttf", std::fs::read(site().join("page-font.ttf")).unwrap()))).cors(false),
    );
    unchecked.loaded().unwrap();
    assert_eq!(width(&unchecked, "span"), 80.0);
}

#[test]
fn the_page_s_content_security_policy_is_applied() {
    let page = "<!doctype html><meta http-equiv=Content-Security-Policy content=\"style-src 'self'\">\
                <link rel=stylesheet href=https://evil.example/a.css><link rel=stylesheet href=b.css><p>x</p>";
    let asked = Arc::new(Mutex::new(Vec::new()));
    let load = |asked: &Arc<Mutex<Vec<String>>>| {
        let asked = asked.clone();
        from_fn(move |request| {
            asked.lock().unwrap().push(request.url.clone());
            css("p { width: 10px }")
        })
    };
    window(page, load(&asked)).loaded().unwrap();
    assert_eq!(*asked.lock().unwrap(), ["https://example.com/b.css"]);
    asked.lock().unwrap().clear();
    window(page, load(&asked).csp(false)).loaded().unwrap();
    assert_eq!(asked.lock().unwrap().len(), 2);
}

#[test]
fn an_image_with_several_sources_asks_for_the_one_that_fits() {
    let asked = Arc::new(Mutex::new(Vec::new()));
    let seen = asked.clone();
    let window = window(
        "<!doctype html><img srcset='one.png 1x, two.png 2x'>\
         <picture><source media='(min-width: 5000px)' srcset=wide.png><source media='(min-width: 100px)' srcset=normal.png><img src=small.png></picture>",
        from_fn(move |request| {
            seen.lock().unwrap().push(request.url.strip_prefix(URL).unwrap().to_owned());
            Ok(Response::ok("image/png", std::fs::read(site().join("square.png")).unwrap()))
        }),
    );
    window.loaded().unwrap();
    asked.lock().unwrap().sort();
    assert_eq!(*asked.lock().unwrap(), ["normal.png", "one.png"]);
}

/// A window is never scrolled, so nothing would bring a lazy image into view: it is asked for with the others.
#[test]
fn a_lazy_image_is_loaded_with_the_page() {
    let window = window(
        "<!doctype html><body style='margin: 0'><p style='height: 9000px'></p><img loading=lazy src=a.png>",
        from_fn(|_| Ok(Response::ok("image/png", std::fs::read(site().join("square.png")).unwrap()))),
    );
    window.loaded().unwrap();
    let image = HtmlImageElement::downcast(&element(&window.document(), "img")).unwrap();
    assert_eq!(image.natural_width(), 8);
}

// ---- The size of an image in the layout --------------------------------------------------------------------------

/// A black PNG of any size.
fn png(width: u32, height: u32) -> Vec<u8> {
    fn chunk(file: &mut Vec<u8>, kind: &[u8; 4], data: &[u8]) {
        file.extend((data.len() as u32).to_be_bytes());
        let start = file.len();
        file.extend(kind);
        file.extend(data);
        let mut crc = !0u32;
        for byte in &file[start..] {
            crc ^= u32::from(*byte);
            for _ in 0..8 {
                crc = if crc & 1 == 1 { crc >> 1 ^ 0xedb8_8320 } else { crc >> 1 };
            }
        }
        file.extend((!crc).to_be_bytes());
    }
    let mut header = Vec::new();
    header.extend(width.to_be_bytes());
    header.extend(height.to_be_bytes());
    header.extend([1, 0, 0, 0, 0]); // one bit of grey for each pixel
    // Every row has a filter byte and its pixels, all zero, in a zlib stream of blocks that are not compressed.
    let rows = vec![0u8; (1 + width.div_ceil(8) as usize) * height as usize];
    let mut data = vec![0x78, 0x01];
    let mut blocks = rows.chunks(0xffff).peekable();
    while let Some(block) = blocks.next() {
        data.push(u8::from(blocks.peek().is_none()));
        data.extend((block.len() as u16).to_le_bytes());
        data.extend((!(block.len() as u16)).to_le_bytes());
        data.extend(block);
    }
    // Its checksum (Adler-32) of bytes that are all zero.
    data.extend(((rows.len() as u32 % 65521) << 16 | 1).to_be_bytes());
    let mut file = b"\x89PNG\r\n\x1a\n".to_vec();
    chunk(&mut file, b"IHDR", &header);
    chunk(&mut file, b"IDAT", &data);
    chunk(&mut file, b"IEND", &[]);
    file
}

/// Answers `<width>x<height>.png` with an image of that size, and nothing else.
fn images_of_any_size() -> Load {
    from_fn(|request| {
        let name = request.url.strip_prefix(URL).unwrap();
        let size = name.strip_suffix(".png").and_then(|name| name.split_once('x'));
        match size.and_then(|(width, height)| Some((width.parse().ok()?, height.parse().ok()?))) {
            Some((width, height)) => Ok(Response::ok("image/png", png(width, height))),
            None => Err(LoadError::new(ErrorKind::NotFound, "no such image")),
        }
    })
}

/// Loads a page with the elements of `cases` in a body 800 pixels wide, and compares the size of the `[id]` in each.
fn assert_sizes(cases: &[(&str, [f64; 2])]) {
    for (html, size) in cases {
        let window = window(&format!("<!doctype html><body style='margin: 0'>{html}"), images_of_any_size());
        window.loaded().unwrap();
        let [_, _, width, height] = rect(&window, "[id]");
        assert_eq!([width, height], *size, "{html}");
    }
}

#[test]
fn an_image_keeps_its_ratio_however_tall_or_wide_it_is() {
    assert_sizes(&[
        ("<img id=i src=1x100.png style='width: 10px'>", [10.0, 1000.0]),
        ("<img id=i src=1x100.png style='height: 10px'>", [6.0 / 64.0, 10.0]),
        ("<img id=i src=100x1.png style='width: 10px'>", [10.0, 6.0 / 64.0]),
        ("<img id=i src=100x1.png style='height: 10px'>", [1000.0, 10.0]),
        ("<img id=i src=1x100.png width=10>", [10.0, 1000.0]),
        ("<img id=i src=1x5000.png style='max-width: 100%'>", [1.0, 5000.0]),
        ("<img id=i src=1x5000.png style='max-height: 50px; min-width: 2px'>", [2.0, 50.0]),
        ("<img id=i src=100x7000.png style='height: 700px'>", [10.0, 700.0]),
        ("<img id=i src=1600x900.png style='width: 900px'>", [900.0, 506.25]),
        ("<img id=i src=1600x900.png style='height: 450px'>", [800.0, 450.0]),
        ("<img id=i src=1600x900.png height=450>", [800.0, 450.0]),
        ("<img id=i src=400x300.png style='width: 800px'>", [800.0, 600.0]),
    ]);
}

#[test]
fn an_image_follows_its_minimum_and_maximum_sizes() {
    assert_sizes(&[
        // Both sizes are auto: the table of CSS 2, 10.4.
        ("<img id=i src=1600x900.png style='max-width: 100%'>", [800.0, 450.0]),
        ("<img id=i src=1600x900.png style='display: block; max-width: 100%'>", [800.0, 450.0]),
        ("<img id=i src=1600x900.png style='max-height: 90px'>", [160.0, 90.0]),
        ("<img id=i src=1600x900.png style='max-width: 400px; max-height: 300px'>", [400.0, 225.0]),
        ("<img id=i src=1600x900.png style='max-width: 400px; max-height: 90px'>", [160.0, 90.0]),
        ("<img id=i src=1600x900.png style='max-width: 400px; min-height: 300px'>", [400.0, 300.0]),
        ("<img id=i src=1600x900.png style='max-width: 100px; min-height: 1000px'>", [100.0, 1000.0]),
        ("<img id=i src=16x9.png style='min-width: 160px'>", [160.0, 90.0]),
        ("<img id=i src=16x9.png style='min-height: 90px'>", [160.0, 90.0]),
        ("<img id=i src=16x9.png style='min-width: 160px; min-height: 180px'>", [320.0, 180.0]),
        ("<img id=i src=16x9.png style='min-width: 160px; min-height: 45px'>", [160.0, 90.0]),
        ("<img id=i src=16x9.png style='min-width: 160px; max-height: 5px'>", [160.0, 5.0]),
        // With width and height attributes, which `height: auto` gives up for the ratio.
        ("<img id=i src=1600x900.png width=1600 height=900 style='max-width: 100%; height: auto'>", [800.0, 450.0]),
        ("<img id=i src=1600x900.png width=1600 height=900 style='max-width: 100%'>", [800.0, 900.0]),
        // One size is given.
        ("<img id=i src=1600x900.png style='width: 100%; max-width: 400px'>", [400.0, 225.0]),
        ("<img id=i src=1600x900.png style='width: 50%; max-height: 100px'>", [400.0, 100.0]),
        ("<img id=i src=1600x900.png style='height: 450px; max-height: 90px'>", [160.0, 90.0]),
        ("<img id=i src=1600x900.png style='height: 450px; max-width: 100px'>", [100.0, 450.0]),
        // The border box counts when box-sizing says so.
        ("<img id=i src=1600x900.png style='box-sizing: border-box; padding: 10px; max-width: 100%'>", [800.0, 458.75]),
        ("<img id=i src=16x9.png style='box-sizing: border-box; border: 10px solid; min-width: 180px'>", [180.0, 110.0]),
        ("<img id=i src=1600x900.png style='box-sizing: border-box; padding: 10px; height: 110px'>", [180.0, 110.0]),
    ]);
}

#[test]
fn an_image_takes_the_aspect_ratio_of_its_style() {
    assert_sizes(&[
        ("<img id=i src=16x9.png style='width: 100px; aspect-ratio: 1'>", [100.0, 100.0]),
        ("<img id=i src=16x9.png style='height: 100px; aspect-ratio: 2'>", [200.0, 100.0]),
        // The natural width stays, and the height follows from it.
        ("<img id=i src=1600x900.png style='aspect-ratio: 4'>", [1600.0, 400.0]),
        ("<div style='display: flex; align-items: start'><img id=i src=160x90.png style='aspect-ratio: 4'></div>", [160.0, 40.0]),
        ("<img id=i src=1600x900.png style='aspect-ratio: 4; max-width: 100%'>", [800.0, 200.0]),
        ("<img id=i src=1600x900.png style='aspect-ratio: 4; max-height: 100px'>", [400.0, 100.0]),
        // With auto, the image's own ratio wins once it has one.
        ("<img id=i src=1600x900.png style='width: 160px; aspect-ratio: auto 1'>", [160.0, 90.0]),
        ("<img id=i src=missing style='width: 160px; aspect-ratio: auto 1'>", [160.0, 160.0]),
        // The ratio is one of the box that box-sizing names, except with auto.
        ("<img id=i src=16x9.png style='padding: 10px; width: 100px; aspect-ratio: 2'>", [120.0, 70.0]),
        ("<img id=i src=16x9.png style='box-sizing: border-box; padding: 10px; width: 120px; aspect-ratio: 2'>", [120.0, 60.0]),
        ("<img id=i src=16x9.png style='box-sizing: border-box; padding: 10px; height: 60px; aspect-ratio: 2'>", [120.0, 60.0]),
        ("<img id=i src=missing style='box-sizing: border-box; padding: 10px; width: 120px; aspect-ratio: auto 2'>", [120.0, 70.0]),
    ]);
}

#[test]
fn an_image_is_sized_the_same_wherever_it_stands() {
    assert_sizes(&[
        ("<p style='width: 400px'>x <span><img id=i src=1600x900.png style='max-width: 100%'></span></p>", [400.0, 225.0]),
        ("<img id=i src=1600x900.png style='float: right; max-width: 100%'>", [800.0, 450.0]),
        ("<img id=i src=1600x900.png style='position: absolute; max-width: 50%'>", [400.0, 225.0]),
        ("<img id=i src=1600x900.png style='position: absolute; height: 75%'>", [800.0, 450.0]),
        // Percentages of a height that is given, and of one that follows from the content.
        ("<div style='height: 90px'><img id=i src=1600x900.png style='max-height: 100%'></div>", [160.0, 90.0]),
        ("<div style='height: 90px'><img id=i src=1600x900.png style='height: 50%'></div>", [80.0, 45.0]),
        ("<div><img id=i src=16x9.png style='height: 50%; max-height: 50%'></div>", [16.0, 9.0]),
        // Containers that are as wide as the image in them.
        ("<div id=d style='float: left'><img src=1600x900.png style='height: 90px; display: block'></div>", [160.0, 90.0]),
        ("<div id=d style='float: left; font-size: 0; line-height: 0'><img src=1600x900.png style='height: 90px'></div>", [160.0, 90.0]),
        ("<div id=d style='float: left'><img src=1600x900.png style='max-width: 100%; display: block'></div>", [800.0, 450.0]),
        ("<div id=d style='float: left'><img src=16x9.png style='max-width: 100%; display: block'></div>", [16.0, 9.0]),
        // An image that did not load has the ratio of its attributes.
        ("<img id=i src=missing width=1600 height=900 style='max-width: 100%; height: auto'>", [800.0, 450.0]),
        // The icon of an image that did not load is a square.
        ("<img id=i src=missing style='width: 100px'>", [100.0, 100.0]),
    ]);
}

#[test]
fn an_svg_image_without_a_ratio_is_not_given_one() {
    for (svg, size) in [("width='100' height='50'", [200.0, 100.0]), ("width='100'", [200.0, 150.0]), ("width='100' viewBox='0 0 16 9'", [200.0, 112.5])] {
        let window = window(
            "<!doctype html><body style='margin: 0'><img src=a.svg style='width: 200px'>",
            from_fn(move |_| Ok(Response::ok("image/svg+xml", format!("<svg xmlns='http://www.w3.org/2000/svg' {svg}/>")))),
        );
        window.loaded().unwrap();
        assert_eq!(rect(&window, "img")[2..], size, "{svg}");
    }
}

/// Such an image is as wide as its container.
#[test]
fn an_svg_image_with_only_a_ratio_is_as_wide_as_its_container() {
    let window = window(
        "<!doctype html><body style='margin: 0'><div style='width: 320px'><img src=a.svg></div>",
        from_fn(|_| Ok(Response::ok("image/svg+xml", "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 9'/>"))),
    );
    window.loaded().unwrap();
    assert_eq!(rect(&window, "img")[2..], [320.0, 180.0]);
}

/// An SVG image may have a width and no height: the other size comes from the viewBox, or else is a browser's default.
#[test]
fn an_svg_image_with_one_size_of_its_own() {
    for (svg, style, size) in [
        ("width='100'", "", [100.0, 150.0]),
        ("height='50'", "", [300.0, 50.0]),
        ("width='160' viewBox='0 0 16 9'", "", [160.0, 90.0]),
        ("height='90' viewBox='0 0 16 9'", "", [160.0, 90.0]),
        ("width='160' viewBox='0 0 16 9'", "height: 45px", [80.0, 45.0]),
        ("", "", [300.0, 150.0]),
        ("viewBox='0 0 16 9'", "aspect-ratio: 2", [320.0, 160.0]),
        // A height of 0 gives a width of 0 through the ratio, unless the style names a size.
        ("height='0' viewBox='0 0 16 9'", "", [0.0, 0.0]),
        ("height='0' viewBox='0 0 16 9'", "height: 45px", [80.0, 45.0]),
        ("height='0'", "", [300.0, 0.0]),
    ] {
        let window = window(
            &format!("<!doctype html><body style='margin: 0'><div style='width: 320px'><img src=a.svg style='{style}'></div>"),
            from_fn(move |_| Ok(Response::ok("image/svg+xml", format!("<svg xmlns='http://www.w3.org/2000/svg' {svg}/>")))),
        );
        window.loaded().unwrap();
        assert_eq!(rect(&window, "img")[2..], size, "{svg} with {style}");
    }
}

#[test]
fn an_image_is_sized_by_keywords_containment_and_percentages() {
    assert_sizes(&[
        ("<img id=i src=16x9.png style='max-width: min-content'>", [16.0, 9.0]),
        // Nothing to stretch to: the height of the body follows from its content.
        ("<img id=i src=1600x900.png style='width: 160px; height: stretch'>", [160.0, 90.0]),
        ("<img id=i src=16x9.png style='contain: size'>", [0.0, 0.0]),
        ("<img id=i src=16x9.png style='writing-mode: vertical-rl'>", [16.0, 9.0]),
        ("<div style='height: 180px'><div style='height: 50%'><img id=i src=16x9.png style='height: 100%'></div></div>", [160.0, 90.0]),
        ("<div style='height: 110px; box-sizing: border-box; padding: 10px'><img id=i src=16x9.png style='height: 100%'></div>", [160.0, 90.0]),
    ]);
}

/// The boxes exist before the images arrive, in every kind of container.
#[test]
fn a_page_that_was_laid_out_follows_the_images_that_arrive() {
    for (container, item) in [
        ("display: flex; align-items: flex-start", ""),
        ("display: grid; justify-items: start; align-items: start", ""),
        ("float: left", "display: block"),
        ("display: table-cell", "display: block"),
        ("columns: 1", "display: block"),
        ("position: absolute", "display: block"),
        ("font-size: 0; line-height: 0", ""),
    ] {
        let html = format!("<!doctype html><body style='margin: 0'><div id=c style='{container}'><img style='{item}' src=160x90.png></div>");
        let window = window(&html, images_of_any_size());
        assert_eq!(rect(&window, "img")[2..], [0.0, 0.0], "{container}, before");
        window.loaded().unwrap();
        assert_eq!(rect(&window, "img")[2..], [160.0, 90.0], "{container}, after");
        assert_eq!(rect(&window, "#c")[3], 90.0, "{container}, the container");
    }
}

/// An image that did not load leaves room for the icon browsers show, and for its alternative text.
#[test]
fn an_image_that_did_not_load_is_as_large_as_in_a_browser() {
    // WebKit's icon has 16 pixels a side, and two pixels around it.
    assert_sizes(&[("<img id=i src=missing style='display: block'>", [20.0, 20.0])]);
    let window = window("<!doctype html><img src=missing alt='A picture of nothing in particular'>", images_of_any_size());
    window.loaded().unwrap();
    assert!(width(&window, "img") > 100.0, "{}", width(&window, "img"));
}

/// Images in an SVG drawing and in generated content tell their boxes too when they arrive.
#[test]
fn images_outside_img_elements_load_into_a_page_that_is_laid_out() {
    let html = "<!doctype html><body style='margin: 0'><style>#g::before { content: url(30x20.png); display: block; height: 20px }</style>\
                <svg width=50 height=50 style='display: block'><image href=20x10.png></image></svg><div id=g style='width: max-content'></div>";
    let window = window(html, images_of_any_size());
    rect(&window, "#g");
    window.loaded().unwrap();
    assert_eq!(rect(&window, "#g"), [0.0, 50.0, 30.0, 20.0]);
}

// ---- After the page has loaded, and windows that do not load ----------------------------------------------------

#[test]
fn what_is_added_later_loads_when_the_window_is_waited_for_again() {
    let window = window(
        "<!doctype html><body style='margin: 0'><div id=after>x</div>",
        from_fn(|request| match request.url.strip_prefix(URL).unwrap() {
            "a.png" => Ok(Response::ok("image/png", std::fs::read(site().join("square.png")).unwrap())),
            "b.css" => css("img { padding-top: 5px }"),
            other => panic!("{other} was not asked for"),
        }),
    );
    let heard = Arc::new(Mutex::new(Vec::new()));
    listen(&window.event_target(), "load", &heard);
    window.loaded().unwrap();
    assert_eq!(*heard.lock().unwrap(), ["load the document"]);

    let document = window.document();
    let image = document.create_element("img", None).unwrap();
    image.set_attribute("style", "display: block").unwrap();
    image.set_attribute("src", "a.png").unwrap();
    let after = element(&document, "#after");
    after.parent_node().unwrap().insert_before(&image, Some(&after)).unwrap();
    assert_eq!(rect(&window, "#after")[1], 0.0, "the image has no size before it is there");
    window.loaded().unwrap();
    assert_eq!(rect(&window, "#after")[1], 8.0, "the layout follows the image");

    let link = document.create_element("link", None).unwrap();
    link.set_attribute("rel", "stylesheet").unwrap();
    link.set_attribute("href", "b.css").unwrap();
    element(&document, "head").append_child(&link).unwrap();
    window.loaded().unwrap();
    assert_eq!(rect(&window, "#after")[1], 13.0, "and the sheet");
    assert_eq!(heard.lock().unwrap().iter().filter(|h| *h == "load the document").count(), 1, "a page loads once");
}

/// A rule added through a style sheet object leaves the elements as they are, but may name a new image.
#[test]
fn a_rule_added_later_loads_its_image() {
    let asked = Arc::new(Mutex::new(Vec::new()));
    let sink = asked.clone();
    let window = window(
        "<!doctype html><style>p { color: green }</style><p>x</p>",
        from_fn(move |request| {
            sink.lock().unwrap().push(request.url.strip_prefix(URL).unwrap().to_owned());
            Ok(Response::ok("image/png", png(8, 8)))
        }),
    );
    window.loaded().unwrap();
    assert!(asked.lock().unwrap().is_empty());
    let sheet = window.document().style_sheets().item(0).unwrap().unwrap();
    CssStyleSheet::downcast(&sheet).unwrap().insert_rule("p { background-image: url(a.png) }", 1).unwrap();
    window.loaded().unwrap();
    assert_eq!(*asked.lock().unwrap(), ["a.png"]);
    window.loaded().unwrap();
    assert_eq!(asked.lock().unwrap().len(), 1, "it is asked for once");
}

/// In a window that animates too, the first frame waits for the page's style sheets, as in a browser. Before they arrive the page
/// has no styles, and going from none to those of a sheet is no transition.
#[test]
fn animations_start_with_the_styles_that_were_loaded() {
    let sheet = "p { opacity: 0.5; width: 100px; background: url(a.png); transition: opacity 1s linear }
        .out { opacity: 0 }
        div { width: 0; animation: grow 1s linear forwards }
        @keyframes grow { to { width: 200px } }";
    let window = Window::new(WindowInit {
        html: Some("<!doctype html><link rel=stylesheet href=late.css><p></p><div></div>".into()),
        base_url: Some(URL.into()),
        engines: vec![
            Engine::Style,
            Engine::Layout,
            Engine::Animations,
            Engine::Load(from_fn(move |request| match request.kind {
                Kind::Style if request.url.ends_with("late.css") => css(&format!("@import 'second.css'; {sheet}")),
                Kind::Style => css("p { height: 10px }"),
                _ => Ok(Response::ok("image/png", png(8, 8))),
            })),
        ],
        ..Default::default()
    })
    .unwrap();
    let document = window.document();
    let p = element(&document, "p");
    let opacity = || window.get_computed_style(&p, None).unwrap().get_property_value("opacity").unwrap();
    window.loaded().unwrap();
    assert_eq!(opacity(), "0.5", "the sheet's value at once");
    window.advance(250.0).unwrap();
    assert_eq!(opacity(), "0.5", "no transition runs");
    assert_eq!(width(&window, "div"), 50.0, "the sheet's animation started with the first frame");
    p.set_class_name("out").unwrap();
    window.loaded().unwrap();
    window.advance(500.0).unwrap();
    assert_eq!(opacity(), "0.25", "a change after that is a transition");
    assert_eq!(width(&window, "div"), 150.0);
}

#[test]
fn without_the_engine_nothing_is_asked_for_and_loaded_returns_at_once() {
    let window = Window::new(WindowInit { html: Some("<link rel=stylesheet href=a.css><p>x</p>".into()), engines: vec![Engine::Style], ..Default::default() }).unwrap();
    window.loaded().unwrap();
    assert!(window.poll_loaded().unwrap());
    assert!(!window.has_engine(Engine::Load(from_fn(|_| css("")))));
}

#[test]
fn the_load_engine_works_without_styles_and_layout() {
    let asked = Arc::new(AtomicBool::new(false));
    let sink = asked.clone();
    let window = Window::new(WindowInit {
        html: Some("<!doctype html><img src=a.png>".into()),
        base_url: Some(URL.into()),
        engines: vec![Engine::Load(from_fn(move |_| {
            sink.store(true, SeqCst);
            Ok(Response::ok("image/png", std::fs::read(site().join("square.png")).unwrap()))
        }))],
        ..Default::default()
    })
    .unwrap();
    window.loaded().unwrap();
    assert!(asked.load(SeqCst));
    let image = HtmlImageElement::downcast(&element(&window.document(), "img")).unwrap();
    assert_eq!((image.natural_width(), image.natural_height(), image.complete()), (8, 8, true));
}

#[test]
fn a_file_that_is_not_an_image_is_an_error() {
    let window = window("<!doctype html><img src=a.png>", from_fn(|_| Ok(Response::ok("image/png", "<html>sign in first</html>"))));
    let heard = Arc::new(Mutex::new(Vec::new()));
    let document = window.document();
    listen(&document, "load", &heard);
    listen(&document, "error", &heard);
    window.loaded().unwrap();
    assert_eq!(*heard.lock().unwrap(), ["error IMG"]);
}

#[test]
fn load_without_a_hook_says_what_to_add() {
    // Only a C caller can leave the hook out.
    let engines = [margen::sys::MARGEN_ENGINE_LOAD as margen::sys::margen_engine];
    let mut init = core::mem::MaybeUninit::<margen::sys::margen_window_init>::zeroed();
    let mut window = core::ptr::null_mut();
    // SAFETY: the struct is filled by the default function, and the engine list outlives the call.
    let status = unsafe {
        margen::sys::margen_window_init_default(init.as_mut_ptr());
        let mut init = init.assume_init();
        init.engines = engines.as_ptr();
        init.engine_count = engines.len();
        margen::sys::margen_window_new(&init, &mut window)
    };
    let error = margen::runtime::check(status).unwrap_err();
    assert!(window.is_null() && error.message.contains("load_hook"), "{error:?}");
}
