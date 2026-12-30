// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! HTML in, PNG out: an example that takes a page through every Margen crate on the way from markup to pixels.
//!
//! ```text
//! HTML text
//!   │  markdom      parses it into a DOM (domtree)
//!   │  cssstyle     resolves the computed style of every element
//!   │  boxlayout    lays the boxes and lines of text out in the viewport
//!   │  boxpaint     decides what is drawn and in which order
//!   │  paintlist    records the drawing as a display list (text through textshape)
//!   │  pixpaint     replays the list into pixels with Skia
//!   ▼
//! PNG file
//! ```
//!
//! [`render`] runs the steps one after the other; read it to see how the crates fit together. The code between the
//! crates lives in this example, not in a crate: each crate stays usable on its own, and a program that wants a
//! different path (its own renderer instead of Skia, say) joins them differently.
//!
//! ```no_run
//! let page = "<!DOCTYPE html><h1 style='color: teal'>Hello</h1><p>From HTML to pixels.</p>";
//! let picture = html_to_png::render(page, &html_to_png::Options::default()).unwrap();
//! std::fs::write("hello.png", picture.to_png()).unwrap();
//! ```
//!
//! What the path cannot do yet is listed in the README next to this file.

pub mod png;
pub mod record;
pub mod scene;
pub mod style;

use boxpaint::PaintOptions;
use domtree::Document;
use margen_host_std::fonts::SystemFonts;
use paintlist::{DisplayList, GraphicsContext, Recorder};
use pixpaint::Surface;
use scene::Scene;
use std::path::Path;
use textshape::FontList;

pub use textshape::FontSet;

/// How a page is rendered.
#[derive(Clone, Debug, PartialEq)]
pub struct Options {
    /// The viewport in CSS pixels: the width the page is laid out in, and the part of it the picture shows.
    pub width: u32,
    pub height: u32,
    /// Device pixels per CSS pixel. At 2, a 400 x 300 viewport makes an 800 x 600 picture, as on a high-density
    /// screen.
    pub scale: f32,
    /// What is under the page, as red, green, blue, alpha: browsers show white where a page paints nothing.
    /// `None` leaves those pixels transparent.
    pub background: Option<[u8; 4]>,
}

impl Default for Options {
    fn default() -> Options {
        Options { width: 800, height: 600, scale: 1.0, background: Some([255, 255, 255, 255]) }
    }
}

/// Why a page could not be rendered.
#[derive(Debug)]
pub enum Error {
    /// The markup could not be parsed into the document.
    Markup(domtree::DomError),
    /// The page could not be laid out. `boxlayout` names what it does not lay out yet (flex, grid, form controls...).
    Layout(boxlayout::LayoutError),
    /// The page was laid out but needs something this path does not paint correctly yet.
    NotSupported(String),
    /// A picture of this size cannot be made (a side is zero, or it is too large).
    PictureSize { width: u32, height: u32 },
}

impl std::fmt::Display for Error {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Error::Markup(error) => write!(f, "the markup could not be parsed: {error:?}"),
            Error::Layout(error) => write!(f, "the page could not be laid out: {error}"),
            Error::NotSupported(what) => write!(f, "not painted yet: {what}"),
            Error::PictureSize { width, height } => write!(f, "a picture of {width} x {height} pixels cannot be made"),
        }
    }
}

impl std::error::Error for Error {}

/// A rendered page.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Picture {
    /// The size in pixels: the viewport times the scale.
    pub width: u32,
    pub height: u32,
    /// The pixels, rows top to bottom, 4 bytes each: red, green, blue, alpha, not premultiplied, in sRGB.
    pub rgba: Vec<u8>,
    /// Style the page uses that is not painted yet, such as "`box-shadow` on <div>": where this picture knowingly
    /// differs from a browser's.
    pub not_painted: Vec<String>,
}

impl Picture {
    /// The pixel at (`x`, `y`) as red, green, blue, alpha.
    pub fn pixel(&self, x: u32, y: u32) -> [u8; 4] {
        assert!(x < self.width && y < self.height, "pixel ({x}, {y}) of a {} x {} picture", self.width, self.height);
        let at = (y as usize * self.width as usize + x as usize) * 4;
        [self.rgba[at], self.rgba[at + 1], self.rgba[at + 2], self.rgba[at + 3]]
    }

    /// The picture as a PNG file.
    pub fn to_png(&self) -> Vec<u8> {
        png::encode(self.width, self.height, &self.rgba)
    }
}

/// The size of the picture in pixels.
fn picture_size(options: &Options) -> Result<(u32, u32), Error> {
    let scaled = |length: u32| (length as f32 * options.scale).round();
    let (width, height) = (scaled(options.width), scaled(options.height));
    let usable = |pixels: f32| pixels >= 1.0 && pixels <= 32767.0;
    if !options.scale.is_finite() || !usable(width) || !usable(height) {
        return Err(Error::PictureSize { width: options.width, height: options.height });
    }
    Ok((width as u32, height as u32))
}

/// Renders `html` to pixels: the whole path, one crate after the other.
pub fn render(html: &str, options: &Options) -> Result<Picture, Error> {
    let (width, height) = picture_size(options)?;
    let (list, not_painted) = display_list(html, options)?;

    // pixpaint: a raster surface is a graphics context too, so the display list is replayed into it as it would be
    // into any other renderer.
    let mut surface = Surface::new(width, height).ok_or(Error::PictureSize { width, height })?;
    list.replay(&mut surface);
    Ok(Picture { width, height, rgba: surface.pixels(), not_painted })
}

/// Renders `html` to a display list, the backend-neutral record of everything that is drawn, and says what the page
/// uses that is not painted yet. A renderer other than `pixpaint` would start from here.
pub fn display_list(html: &str, options: &Options) -> Result<(DisplayList, Vec<String>), Error> {
    let (width, height) = picture_size(options)?;
    // paintlist needs a paint backend in the process; pixpaint's is the Skia one. Naming it here makes sure the
    // linker keeps it in a program that only records and never makes a surface (see `pixpaint::install`).
    pixpaint::install();
    // The fonts layout measures text in come from a font backend; textshape's is the Skia one, on the bundled fonts or
    // on those of a `FontSet` (see `fonts_from`). Without one every font would be empty and text would have no width.
    textshape::install();

    // domtree + markdom: an empty document, then the markup parsed into it. The viewport comes first: style sheets
    // in the markup are matched against it as they are parsed (media queries, viewport units).
    let document = Document::new("about:blank");
    cssstyle::set_viewport(&document, options.width, options.height);
    markdom::parse_html_document(&document, html).map_err(Error::Markup)?;

    // cssstyle + boxlayout: layout asks the style layer for the computed style of each element as it builds the
    // boxes, then places them and breaks the text into lines.
    let layout = boxlayout::layout(&document).map_err(Error::Layout)?;

    // boxpaint: the boxes, with the style painting reads, in the order CSS draws them. The items are plain data in
    // CSS pixels; nothing is drawn yet.
    let scene = Scene::build(&document, &layout, options.width, options.height);
    let items = match &scene {
        Some(scene) => boxpaint::paint(&scene.tree, &PaintOptions { device_pixel_ratio: options.scale }),
        None => Vec::new(),
    };

    // paintlist: a recorder is a graphics context that keeps every call as a display list item.
    let mut recorder = Recorder::new(width as f32, height as f32);
    recorder.scale(options.scale, options.scale);
    if let Some(background) = options.background {
        recorder.fill_rect_with_color(gfxtypes::Rect::new(0.0, 0.0, options.width as f32, options.height as f32), background);
    }
    let mut not_painted = Vec::new();
    if let Some(scene) = scene {
        record::draw(&items, &scene, &mut recorder)?;
        not_painted = scene.not_painted;
    }
    Ok((recorder.take(), not_painted))
}

/// The font files in `directory` and its subdirectories, as the fonts to render pages with instead of the bundled ones. An
/// error when there is no font file in it that can be read.
///
/// Pages are rendered with these fonts inside [`FontSet::run`]; elsewhere in the process the fonts stay as they were:
///
/// ```no_run
/// # fn main() -> Result<(), Box<dyn std::error::Error>> {
/// let fonts = html_to_png::fonts_from("my-fonts".as_ref())?;
/// let picture = fonts.run(|| html_to_png::render("<h1>Hello</h1>", &html_to_png::Options::default()))?;
/// # Ok(()) }
/// ```
///
/// Text in a family that the directory does not have, `serif` for example, is drawn with one of its fonts too.
pub fn fonts_from(directory: &Path) -> std::io::Result<FontSet> {
    // Reading a directory that is not there gives the reason; the font service only finds no fonts in it.
    std::fs::read_dir(directory)?;
    // margen-host-std lists the faces of the files, and textshape opens them.
    textshape::install();
    let mut fonts = FontList::empty();
    if fonts.add_from(&SystemFonts::with_directories(vec![directory.to_path_buf()]), |_| true) == 0 {
        return Err(std::io::Error::new(std::io::ErrorKind::NotFound, "no font files (.ttf, .otf, .ttc or .otc) in this directory"));
    }
    Ok(FontSet::new(&fonts))
}
