//! Shared test material: a hand-built snapshot of a small document that fills every column, and a
//! strict JSON syntax checker.
//!
//! The document, as HTML:
//!
//! ```html
//! <html><body id="top" class="main page" data-note="...quotes, backslash, control characters...">
//!   <p class="intro">::before Hello, wörld — “quoted” ::after</p>
//!   <img src="cat.png" alt="A cat 🐱">
//!   <div dir="rtl">שלום עולם</div>        (transformed, clips its overflow, scrolls)
//!   <ul><li>item</li></ul>                 (marker, ::first-letter, ::first-line)
//! </body></html>
//! ```

#![allow(dead_code)]

use docshot::*;

/// The variants the tests and the C++ parity fixtures use: (file stem, sections).
pub const VARIANTS: &[(&str, Sections)] = &[
    ("all", Sections::ALL),
    // Everything format 0.1 can hold: the engine's C++ codec must agree on it byte for byte.
    ("all-but-images", bits(15)),
    ("tree", Sections::TREE),
    ("boxes", Sections::BOXES),
    ("boxes-styles", bits(2 | 4)),
    ("boxes-fragments", bits(2 | 8)),
    ("none", Sections::NONE),
];

/// Sections from a bit mask, for the table above.
pub const fn bits(mask: u32) -> Sections {
    match Sections::from_bits(mask) {
        Some(s) => s,
        None => panic!("unknown section bits"),
    }
}

fn r(x: f32, y: f32, width: f32, height: f32) -> Rect {
    Rect::new(x, y, width, height)
}

fn edges(all: f32) -> Insets {
    Insets::new(all, all, all, all)
}

/// The test document with the given sections, captured the way the engine does: a section that
/// is not requested leaves its tables empty, and references into a missing table are `NONE`.
pub fn document(sections: Sections) -> Snapshot {
    let sections = sections.normalized();
    let mut s = Snapshot::new(sections, Viewport { width: 800.0, height: 600.0, device_pixel_ratio: 1.5 });
    let mut strings = StringTable::new();
    let tree = sections.contains(Sections::TREE);
    let boxes = sections.contains(Sections::BOXES);
    let styles = sections.contains(Sections::STYLES);
    let fragments = sections.contains(Sections::FRAGMENTS);
    let images = sections.contains(Sections::IMAGES);

    // ---- nodes ----------------------------------------------------------------------------
    let hello = "Hello, wörld — “quoted”";
    let shalom = "שלום עולם";
    if tree {
        let mut node = |parent: i32, kind: NodeKind, name: &str, attrs: &[(&str, &str)], text: Option<&str>| {
            let name = strings.intern(name);
            let attributes: Vec<(u32, u32)> = attrs.iter().map(|(n, v)| (strings.intern(n), strings.intern(v))).collect();
            let find = |key: &str| {
                attrs.iter().position(|(n, _)| *n == key).map_or(NONE, |i| attributes[i].1 as i32)
            };
            let row = Node {
                parent,
                kind,
                name,
                id_attr: find("id"),
                class_attr: find("class"),
                text: text.map_or(NONE, |t| strings.intern(t) as i32),
                principal_box: NONE,
                attributes,
            };
            s.nodes.push(row) as i32
        };
        let document = node(NONE, NodeKind::Document, "", &[], None);
        let html = node(document, NodeKind::Element, "html", &[], None);
        let body = node(
            html,
            NodeKind::Element,
            "body",
            &[
                ("id", "top"),
                ("class", "main page"),
                ("data-note", "say \"hi\" \\ tab\there\nnew line\r\u{1}\u{1f}\u{7f} é 日本 🎉"),
            ],
            None,
        );
        let p = node(body, NodeKind::Element, "p", &[("class", "intro")], None);
        node(p, NodeKind::Text, "", &[], Some(hello));
        node(body, NodeKind::Element, "img", &[("src", "cat.png"), ("alt", "A cat 🐱")], None);
        let div = node(body, NodeKind::Element, "div", &[("dir", "rtl")], None);
        node(div, NodeKind::Text, "", &[], Some(shalom));
        let ul = node(body, NodeKind::Element, "ul", &[], None);
        let li = node(ul, NodeKind::Element, "li", &[], None);
        node(li, NodeKind::Text, "", &[], Some("item"));
    }

    if !boxes {
        s.strings = strings.into_strings();
        return s;
    }

    // ---- styles ---------------------------------------------------------------------------
    let mut style = |props: &[(&str, &str, bool)]| -> i32 {
        if !styles {
            return NONE;
        }
        let properties: Vec<StyleProperty> = props
            .iter()
            .map(|(p, v, used)| StyleProperty { prop: strings.intern(p), value: strings.intern(v), used: *used })
            .collect();
        s.styles.push(&properties) as i32
    };
    let block = style(&[("display", "block", false), ("width", "800px", true), ("margin-top", "0px", true)]);
    let body_style = style(&[
        ("display", "block", false),
        ("width", "784px", true),
        ("margin-top", "8px", true),
        ("font-family", "\"Noto Sans\", serif", false),
    ]);
    let inline_style = style(&[("display", "inline", false)]);
    let empty_style = style(&[]);

    // ---- boxes ----------------------------------------------------------------------------
    let node_of = |row: i32| if tree { row } else { NONE };
    let add = |s: &mut Snapshot,
                   strings: &mut StringTable,
                   parent: i32,
                   node: i32,
                   pseudo: Pseudo,
                   class: &str,
                   anonymous: bool,
                   style: i32,
                   border_box: Rect,
                   local: Rect| {
        let row = s.boxes.push(BoxRow {
            parent,
            node,
            pseudo,
            class_name: strings.intern(class),
            anonymous,
            style,
            border_box,
            local_box: local,
            bounding: border_box,
            padding: Insets::default(),
            border: Insets::default(),
            margin: Insets::default(),
            transform: NONE,
            clip: NONE,
            scroll_width: 0,
            scroll_height: 0,
        }) as i32;
        if node >= 0 && s.nodes.principal_box[node as usize] < 0 {
            s.nodes.principal_box[node as usize] = row;
        }
        row
    };
    let st = &mut strings;
    let view = add(&mut s, st, NONE, node_of(0), Pseudo::None, "RenderView", true, NONE, r(0.0, 0.0, 800.0, 600.0), r(0.0, 0.0, 800.0, 600.0));
    let html = add(&mut s, st, view, node_of(1), Pseudo::None, "RenderBlock", false, block, r(0.0, 0.0, 800.0, 233.5), r(0.0, 0.0, 800.0, 233.5));
    let body = add(&mut s, st, html, node_of(2), Pseudo::None, "RenderBody", false, body_style, r(8.0, 8.0, 784.0, 217.5), r(8.0, 8.0, 784.0, 217.5));
    s.boxes.margin[body as usize] = edges(8.0);
    let p = add(&mut s, st, body, node_of(3), Pseudo::None, "RenderBlock", false, block, r(8.0, 24.0, 784.0, 37.25), r(0.0, 16.0, 784.0, 37.25));
    s.boxes.margin[p as usize] = Insets::new(16.0, 0.0, 16.0, 0.0);
    add(&mut s, st, p, NONE, Pseudo::Before, "RenderInline", true, inline_style, r(8.0, 24.0, 10.0, 18.0), r(0.0, 0.0, 10.0, 18.0));
    let hello_box = add(&mut s, st, p, node_of(4), Pseudo::None, "RenderText", false, NONE, r(18.0, 24.0, 160.333, 37.25), r(10.0, 0.0, 160.333, 37.25));
    add(&mut s, st, p, NONE, Pseudo::After, "RenderInline", true, inline_style, r(178.333, 42.625, 10.0, 18.0), r(170.333, 18.625, 10.0, 18.0));
    let img = add(&mut s, st, body, node_of(5), Pseudo::None, "RenderImage", false, inline_style, r(8.0, 77.25, 66.0, 50.0), r(0.0, 69.25, 66.0, 50.0));
    s.boxes.border[img as usize] = edges(1.0);
    let div = add(&mut s, st, body, node_of(6), Pseudo::None, "RenderBlock", false, block, r(8.0, 131.25, 784.0, 40.0), r(0.0, 123.25, 784.0, 40.0));
    s.boxes.padding[div as usize] = Insets::new(2.0, 4.0, 2.0, 4.0);
    s.boxes.bounding[div as usize] = r(-1.0625, 120.5, 802.125, 61.5);
    s.boxes.scroll_width[div as usize] = 900;
    s.boxes.scroll_height[div as usize] = 40;
    let shalom_box = add(&mut s, st, div, node_of(7), Pseudo::None, "RenderText", false, NONE, r(700.5, 133.25, 87.5, 18.0), r(692.5, 2.0, 87.5, 18.0));
    let wrapper = add(&mut s, st, div, NONE, Pseudo::None, "RenderBlock", true, NONE, r(12.0, 151.25, 776.0, 18.0), r(4.0, 20.0, 776.0, 18.0));
    add(&mut s, st, wrapper, NONE, Pseudo::FirstLine, "RenderInline", true, empty_style, r(12.0, 151.25, 0.0, 18.0), r(0.0, 0.0, 0.0, 18.0));
    let ul = add(&mut s, st, body, node_of(8), Pseudo::None, "RenderBlock", false, block, r(8.0, 187.25, 784.0, 18.0), r(0.0, 179.25, 784.0, 18.0));
    let li = add(&mut s, st, ul, node_of(9), Pseudo::None, "RenderListItem", false, block, r(48.0, 187.25, 744.0, 18.0), r(40.0, 0.0, 744.0, 18.0));
    add(&mut s, st, li, NONE, Pseudo::Marker, "RenderListMarker", true, inline_style, r(30.0, 187.25, 18.0, 18.0), r(-18.0, 0.0, 18.0, 18.0));
    let item_box = add(&mut s, st, li, node_of(10), Pseudo::None, "RenderText", false, NONE, r(48.0, 187.25, 28.0, 18.0), r(0.0, 0.0, 28.0, 18.0));
    add(&mut s, st, li, NONE, Pseudo::FirstLetter, "RenderInline", true, inline_style, r(48.0, 187.25, 7.0, 18.0), r(0.0, 0.0, 7.0, 18.0));
    add(&mut s, st, body, NONE, Pseudo::Other, "RenderBlock", true, empty_style, r(8.0, 209.25, 784.0, 0.004), r(0.0, 201.25, 784.0, 0.004));

    // The div is rotated by 10 degrees and clips its overflow.
    let (sin, cos) = (10.0f32).to_radians().sin_cos();
    s.transforms.push([cos, sin, 0.0, 0.0, -sin, cos, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0]);
    s.boxes.transform[div as usize] = 0;
    s.clips.push(r(8.0, 131.25, 784.0, 40.0));
    s.boxes.clip[div as usize] = 0;

    // Line boxes are captured with the text runs.
    let lines = if fragments {
        [
            s.lines.push(Line { owner_box: p as u32, rect: r(8.0, 24.0, 170.333, 18.0), baseline: 38.0 }) as i32,
            s.lines.push(Line { owner_box: p as u32, rect: r(8.0, 42.625, 180.333, 18.625), baseline: 56.625 }) as i32,
            s.lines.push(Line { owner_box: div as u32, rect: r(12.0, 133.25, 776.0, 18.0), baseline: 147.25 }) as i32,
            s.lines.push(Line { owner_box: li as u32, rect: r(48.0, 187.25, 744.0, 18.0), baseline: 201.25 }) as i32,
        ]
    } else {
        [NONE; 4]
    };

    // ---- text runs -------------------------------------------------------------------------
    if fragments {
        let sans = strings.intern("Noto Sans");
        let hebrew = strings.intern("Noto Sans Hebrew");
        let run = |s: &mut Snapshot, strings: &mut StringTable, text_box: i32, line: i32, rect: Rect, text: &str, start: u32, family: u32, weight: u16, rtl: bool| {
            s.fragments.push(Fragment {
                text_box: text_box as u32,
                line,
                rect,
                text: strings.intern(text),
                start,
                end: start + text.encode_utf16().count() as u32,
                font_family: family,
                font_size: 16.0,
                font_weight: weight,
                rtl,
            });
        };
        let st = &mut strings;
        run(&mut s, st, hello_box, lines[0], r(18.0, 24.0, 58.5, 18.0), "Hello, ", 0, sans, 400, false);
        run(&mut s, st, hello_box, lines[1], r(8.0, 42.625, 170.333, 18.625), "wörld — “quoted”", 7, sans, 700, false);
        run(&mut s, st, shalom_box, lines[2], r(700.5, 133.25, 87.5, 18.0), shalom, 0, hebrew, 400, true);
        run(&mut s, st, item_box, lines[3], r(48.0, 187.25, 28.0, 18.0), "item", 0, sans, 400, false);
        run(&mut s, st, item_box, NONE, r(76.0, 187.25, 0.0, 18.0), "", 4, sans, 400, false);
    }

    // ---- images -----------------------------------------------------------------------------
    if images {
        let cat = strings.intern("https://example.test/cat.png") as i32;
        let paper = strings.intern("data:image/png;base64,iVBORw0KGgo=") as i32;
        let bullet = strings.intern("bullet.svg") as i32;
        s.images.push(Image { owner_box: img as u32, kind: ImageKind::Content, rect: r(9.0, 78.25, 64.0, 48.0), source: cat, natural_width: 128.0, natural_height: 96.0 });
        s.images.push(Image { owner_box: body as u32, kind: ImageKind::Background, rect: r(8.0, 8.0, 784.0, 217.5), source: paper, natural_width: 1.0, natural_height: 1.0 });
        // A gradient: a generated image with no URL and no natural size.
        s.images.push(Image { owner_box: body as u32, kind: ImageKind::Background, rect: r(8.0, 8.0, 784.0, 217.5), source: NONE, natural_width: 0.0, natural_height: 0.0 });
        s.images.push(Image { owner_box: li as u32, kind: ImageKind::ListMarker, rect: r(30.0, 191.25, 10.0, 10.0), source: bullet, natural_width: 10.0, natural_height: 10.0 });
        s.images.push(Image { owner_box: div as u32, kind: ImageKind::BorderImage, rect: r(8.0, 131.25, 784.0, 40.0), source: cat, natural_width: 128.0, natural_height: 96.0 });
    }

    s.strings = strings.into_strings();
    s
}

/// Strict JSON syntax check (RFC 8259): exactly one value, no trailing commas, no unescaped
/// control characters in strings, only the defined escapes, numbers in JSON's grammar.
pub fn check_json(text: &str) -> Result<(), String> {
    let mut p = JsonChecker { b: text.as_bytes(), i: 0 };
    p.ws();
    p.value(0)?;
    p.ws();
    if p.i != p.b.len() {
        return Err(format!("trailing text at byte {}", p.i));
    }
    Ok(())
}

struct JsonChecker<'a> {
    b: &'a [u8],
    i: usize,
}

impl JsonChecker<'_> {
    fn peek(&self) -> Option<u8> {
        self.b.get(self.i).copied()
    }

    fn fail<T>(&self, what: &str) -> Result<T, String> {
        Err(format!("{what} at byte {}", self.i))
    }

    fn ws(&mut self) {
        while matches!(self.peek(), Some(b' ' | b'\t' | b'\n' | b'\r')) {
            self.i += 1;
        }
    }

    fn expect(&mut self, c: u8) -> Result<(), String> {
        if self.peek() == Some(c) {
            self.i += 1;
            Ok(())
        } else {
            self.fail(&format!("expected '{}'", c as char))
        }
    }

    fn value(&mut self, depth: usize) -> Result<(), String> {
        if depth > 64 {
            return self.fail("nesting too deep");
        }
        match self.peek() {
            Some(b'{') => {
                self.i += 1;
                self.ws();
                if self.peek() == Some(b'}') {
                    self.i += 1;
                    return Ok(());
                }
                loop {
                    self.ws();
                    self.string()?;
                    self.ws();
                    self.expect(b':')?;
                    self.ws();
                    self.value(depth + 1)?;
                    self.ws();
                    match self.peek() {
                        Some(b',') => self.i += 1,
                        Some(b'}') => {
                            self.i += 1;
                            return Ok(());
                        }
                        _ => return self.fail("expected ',' or '}'"),
                    }
                }
            }
            Some(b'[') => {
                self.i += 1;
                self.ws();
                if self.peek() == Some(b']') {
                    self.i += 1;
                    return Ok(());
                }
                loop {
                    self.ws();
                    self.value(depth + 1)?;
                    self.ws();
                    match self.peek() {
                        Some(b',') => self.i += 1,
                        Some(b']') => {
                            self.i += 1;
                            return Ok(());
                        }
                        _ => return self.fail("expected ',' or ']'"),
                    }
                }
            }
            Some(b'"') => self.string(),
            Some(b't') => self.word("true"),
            Some(b'f') => self.word("false"),
            Some(b'n') => self.word("null"),
            Some(b'-' | b'0'..=b'9') => self.number(),
            _ => self.fail("expected a value"),
        }
    }

    fn word(&mut self, w: &str) -> Result<(), String> {
        if self.b[self.i..].starts_with(w.as_bytes()) {
            self.i += w.len();
            Ok(())
        } else {
            self.fail("bad literal")
        }
    }

    fn digits(&mut self) -> usize {
        let start = self.i;
        while matches!(self.peek(), Some(b'0'..=b'9')) {
            self.i += 1;
        }
        self.i - start
    }

    fn number(&mut self) -> Result<(), String> {
        if self.peek() == Some(b'-') {
            self.i += 1;
        }
        match self.peek() {
            Some(b'0') => self.i += 1,
            Some(b'1'..=b'9') => {
                self.digits();
            }
            _ => return self.fail("bad number"),
        }
        if self.peek() == Some(b'.') {
            self.i += 1;
            if self.digits() == 0 {
                return self.fail("bad fraction");
            }
        }
        if matches!(self.peek(), Some(b'e' | b'E')) {
            self.i += 1;
            if matches!(self.peek(), Some(b'+' | b'-')) {
                self.i += 1;
            }
            if self.digits() == 0 {
                return self.fail("bad exponent");
            }
        }
        Ok(())
    }

    fn string(&mut self) -> Result<(), String> {
        self.expect(b'"')?;
        loop {
            match self.peek() {
                None => return self.fail("unterminated string"),
                Some(b'"') => {
                    self.i += 1;
                    return Ok(());
                }
                Some(b'\\') => {
                    self.i += 1;
                    match self.peek() {
                        Some(b'"' | b'\\' | b'/' | b'b' | b'f' | b'n' | b'r' | b't') => self.i += 1,
                        Some(b'u') => {
                            self.i += 1;
                            for _ in 0..4 {
                                if !matches!(self.peek(), Some(c) if c.is_ascii_hexdigit()) {
                                    return self.fail("bad \\u escape");
                                }
                                self.i += 1;
                            }
                        }
                        _ => return self.fail("bad escape"),
                    }
                }
                Some(c) if c < 0x20 => return self.fail("unescaped control character"),
                Some(_) => self.i += 1,
            }
        }
    }
}
