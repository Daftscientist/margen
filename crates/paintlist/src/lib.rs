//! WebKit's drawing vocabulary with no rasteriser: the abstract `GraphicsContext` with its state, paths, gradients,
//! drawable images as backend handles, and the display list. A [`Recorder`] is a graphics context that records every
//! drawing call as a display list item; a [`DisplayList`] lists, dumps and replays those items into any other context.
//!
//! Every answer comes from the engine's own C++ (`Path`, `Gradient`, `NativeImage`, `DisplayList::RecorderImpl`,
//! `DisplayList::DisplayList`, `BifurcatedGraphicsContext`), so a list recorded here is the list WebKit records when it
//! paints. Turning a list into pixels is a paint backend's job (the Skia one lives in a crate above this one). Fonts come
//! from `fontcore`, below this crate; [`TextPainting`] draws a font cascade's text and hands out its [`PaintFont`]s.
//!
//! ```
//! use paintlist::{GraphicsContext, Recorder};
//! use gfxtypes::Rect;
//! paintlist::install_null_backend();
//! let mut recorder = Recorder::new(100.0, 100.0);
//! recorder.set_fill_color([255, 0, 0, 255]);
//! recorder.fill_rect(Rect::new(10.0, 10.0, 20.0, 20.0));
//! let list = recorder.take();
//! // A plain colour change is recorded as the compact inline item, then the fill.
//! assert_eq!(list.item_names(), ["set-inline-fill-color", "fill-rect"]);
//! ```

#![no_std]

extern crate alloc;

use alloc::{borrow::ToOwned, string::String, vec::Vec};
use gfxtypes::{AffineTransform, Point, Rect};
use margen_wtf::engine::{run, NativePtr};
use core::ffi::c_void;
use core::ffi::c_char;

// The native code needs WTF and the WebCore base; make sure their static library is part of the link.
extern crate fontcore;
extern crate margen_wtf;

type RawPoint = margen_paintlist_point;
type RawRect = margen_paintlist_rect;

impl From<Point> for RawPoint {
    fn from(point: Point) -> RawPoint {
        RawPoint { x: point.x, y: point.y }
    }
}

impl From<Rect> for RawRect {
    fn from(rect: Rect) -> RawRect {
        RawRect { x: rect.x, y: rect.y, width: rect.width, height: rect.height }
    }
}

impl From<RawRect> for Rect {
    fn from(rect: RawRect) -> Rect {
        Rect::new(rect.x, rect.y, rect.width, rect.height)
    }
}

/// The crate's C functions, generated from `include/margen/paintlist.h` and `paintlist_text.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
use sys::*;

/// A string the native side allocated with malloc, copied into Rust and freed.
unsafe fn take_string(pointer: *mut c_char, len: usize) -> String {
    let string = String::from_utf8_lossy(core::slice::from_raw_parts(pointer.cast::<u8>(), len)).into_owned();
    margen_paintlist_string_free(pointer);
    string
}

/// Installs the engine's null paint backend (`installNullPaintBackend`) unless a backend is installed already. It answers
/// the questions that need a rasteriser without one: paths stay in the engine's own representation (so no path contains
/// any point), image buffers record display lists, and a glyph run prepared for a display list replays as the glyph
/// drawing it was made from. Recording, dumping and replaying display lists need no backend.
pub fn install_null_backend() {
    // SAFETY: no arguments; the registry keeps the first backend installed.
    run(|| unsafe { margen_paintlist_install_null_backend() });
}

/// Whether a paint backend is installed (the null backend or a rasteriser).
pub fn has_backend() -> bool {
    // SAFETY: no arguments.
    run(|| unsafe { margen_paintlist_has_backend() })
}

/// One element of a path, as the engine walks it (`Path::applyElements`).
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum PathElement {
    MoveTo(Point),
    LineTo(Point),
    QuadTo(Point, Point),
    CubicTo(Point, Point, Point),
    Close,
}

/// A path (WebCore's `Path`): subpaths of lines and curves. Built here, it keeps the engine's own representation (a single
/// segment inline, more as a `PathStream`) until a backend asks for its own.
#[derive(Debug)]
pub struct Path {
    native: NativePtr,
}

impl Path {
    pub fn new() -> Path {
        // SAFETY: a new object, freed in Drop.
        Path { native: run(|| NativePtr::new(unsafe { margen_paintlist_path_new() })) }
    }

    fn add(&mut self, kind: u32, points: &[Point]) -> &mut Path {
        let native = self.native;
        let mut raw = [RawPoint { x: 0.0, y: 0.0 }; 3];
        for (slot, point) in raw.iter_mut().zip(points) {
            *slot = (*point).into();
        }
        // SAFETY: the path is alive; the native side reads as many points as the kind takes, at most three.
        run(move || unsafe { margen_paintlist_path_add(native.get(), kind, raw.as_ptr()) });
        self
    }

    pub fn move_to(&mut self, point: Point) -> &mut Path {
        self.add(0, &[point])
    }

    pub fn line_to(&mut self, point: Point) -> &mut Path {
        self.add(1, &[point])
    }

    pub fn quad_to(&mut self, control: Point, end: Point) -> &mut Path {
        self.add(2, &[control, end])
    }

    pub fn cubic_to(&mut self, control1: Point, control2: Point, end: Point) -> &mut Path {
        self.add(3, &[control1, control2, end])
    }

    pub fn close(&mut self) -> &mut Path {
        self.add(4, &[])
    }

    pub fn add_rect(&mut self, rect: Rect) -> &mut Path {
        self.add(5, &[Point::new(rect.x, rect.y), Point::new(rect.width, rect.height)])
    }

    pub fn add_ellipse_in_rect(&mut self, rect: Rect) -> &mut Path {
        self.add(6, &[Point::new(rect.x, rect.y), Point::new(rect.width, rect.height)])
    }

    pub fn transform(&mut self, transform: &AffineTransform) -> &mut Path {
        let native = self.native;
        let matrix = [transform.a, transform.b, transform.c, transform.d, transform.e, transform.f];
        // SAFETY: the path is alive; six doubles.
        run(move || unsafe { margen_paintlist_path_transform(native.get(), matrix.as_ptr()) });
        self
    }

    pub fn is_empty(&self) -> bool {
        let native = self.native;
        // SAFETY: the path is alive.
        run(move || unsafe { margen_paintlist_path_is_empty(native.get()) })
    }

    /// The exact bounds of the drawn shape (curves bounded by their extremes).
    pub fn bounding_rect(&self) -> Rect {
        let native = self.native;
        // SAFETY: the path is alive.
        run(move || unsafe { margen_paintlist_path_bounding_rect(native.get()) }).into()
    }

    /// Bounds that may be larger than the shape: curves bounded by their control points.
    pub fn fast_bounding_rect(&self) -> Rect {
        let native = self.native;
        // SAFETY: the path is alive.
        run(move || unsafe { margen_paintlist_path_fast_bounding_rect(native.get()) }).into()
    }

    /// Whether the filled path covers `point`. Only a paint backend answers this; with the null backend, or none that
    /// implements it, the answer is false.
    pub fn contains(&self, point: Point, even_odd: bool) -> bool {
        let native = self.native;
        let point = RawPoint::from(point);
        // SAFETY: the path is alive.
        run(move || unsafe { margen_paintlist_path_contains(native.get(), point, even_odd) })
    }

    pub fn elements(&self) -> Vec<PathElement> {
        unsafe extern "C" fn visit(context: *mut c_void, kind: u32, points: *const RawPoint) {
            let elements = &mut *context.cast::<Vec<PathElement>>();
            let points = core::slice::from_raw_parts(points, 3);
            let point = |index: usize| Point::new(points[index].x, points[index].y);
            elements.push(match kind {
                0 => PathElement::MoveTo(point(0)),
                1 => PathElement::LineTo(point(0)),
                2 => PathElement::QuadTo(point(0), point(1)),
                3 => PathElement::CubicTo(point(0), point(1), point(2)),
                _ => PathElement::Close,
            });
        }
        let native = self.native;
        run(move || {
            let mut elements = Vec::new();
            // SAFETY: the path is alive; the visitor only runs during the call.
            unsafe { margen_paintlist_path_elements(native.get(), Some(visit), (&mut elements as *mut Vec<PathElement>).cast()) };
            elements
        })
    }

    /// The path as the engine prints it.
    pub fn to_text(&self) -> String {
        let native = self.native;
        run(move || {
            let mut len = 0;
            // SAFETY: the path is alive; the string is the caller's to free.
            unsafe { take_string(margen_paintlist_path_text(native.get(), &mut len), len) }
        })
    }
}

impl Default for Path {
    fn default() -> Path {
        Path::new()
    }
}

impl Clone for Path {
    fn clone(&self) -> Path {
        let native = self.native;
        // SAFETY: the path is alive; the copy is freed in its own Drop.
        Path { native: run(move || NativePtr::new(unsafe { margen_paintlist_path_clone(native.get()) })) }
    }
}

impl Drop for Path {
    fn drop(&mut self) {
        let native = self.native;
        // SAFETY: made by margen_paintlist_path_new or _clone, freed once.
        run(move || unsafe { margen_paintlist_path_free(native.get()) });
    }
}

/// How a gradient continues past its ends.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Spread {
    #[default]
    Pad,
    Reflect,
    Repeat,
}

/// A gradient (WebCore's `Gradient`): its geometry and colour stops, interpolated in sRGB with premultiplied alpha.
#[derive(Debug)]
pub struct Gradient {
    native: NativePtr,
}

impl Gradient {
    fn new(kind: u32, points: [Point; 2], radii: [f32; 2], spread: Spread) -> Gradient {
        let points = points.map(RawPoint::from);
        let spread = spread as u32;
        // SAFETY: two points and two numbers; the gradient's reference is dropped in Drop.
        Gradient { native: run(move || NativePtr::new(unsafe { margen_paintlist_gradient_new(kind, points.as_ptr(), radii.as_ptr(), spread) })) }
    }

    pub fn linear(start: Point, end: Point, spread: Spread) -> Gradient {
        Gradient::new(0, [start, end], [0.0, 0.0], spread)
    }

    pub fn radial(start: Point, start_radius: f32, end: Point, end_radius: f32, spread: Spread) -> Gradient {
        Gradient::new(1, [start, end], [start_radius, end_radius], spread)
    }

    /// A conic gradient around `center`, starting at `angle` radians.
    pub fn conic(center: Point, angle: f32) -> Gradient {
        Gradient::new(2, [center, center], [angle, 0.0], Spread::Pad)
    }

    /// Adds a stop of colour `rgba` (sRGB, 8 bits a channel) at `offset` (0 to 1).
    pub fn add_stop(&mut self, offset: f32, rgba: [u8; 4]) -> &mut Gradient {
        let native = self.native;
        // SAFETY: the gradient is alive; four bytes.
        run(move || unsafe { margen_paintlist_gradient_add_stop(native.get(), offset, rgba.as_ptr()) });
        self
    }

    pub fn stop_count(&self) -> usize {
        let native = self.native;
        // SAFETY: the gradient is alive.
        run(move || unsafe { margen_paintlist_gradient_stop_count(native.get()) })
    }
}

impl Drop for Gradient {
    fn drop(&mut self) {
        let native = self.native;
        // SAFETY: drops the reference margen_paintlist_gradient_new returned; display lists hold their own.
        run(move || unsafe { margen_paintlist_gradient_free(native.get()) });
    }
}

/// A drawable image (WebCore's `NativeImage`) made of plain pixels: what a host hands the engine for an image it
/// decoded. A paint backend draws it from these pixels; the display list holds it by reference.
#[derive(Debug)]
pub struct Image {
    native: NativePtr,
}

impl Image {
    /// An image of `width` x `height` pixels: rows top to bottom with no padding, 4 bytes each in the order blue, green,
    /// red, alpha, in sRGB (the layout image decoders produce). `None` when `bgra` is not exactly that long.
    pub fn from_bgra(width: u32, height: u32, bgra: &[u8], premultiplied: bool) -> Option<Image> {
        let native = run(move || NativePtr::new(unsafe {
            // SAFETY: the bytes are read during the call, and copied.
            margen_paintlist_image_new(width, height, bgra.as_ptr(), bgra.len(), premultiplied)
        }));
        if native.is_null() {
            return None;
        }
        Some(Image { native })
    }

    /// Takes over one reference to the native `WebCore::NativeImage` at `image`: how a paint backend hands out the
    /// images it makes itself (the Skia backend's hold an `SkImage`, which only its own contexts can draw).
    ///
    /// # Safety
    /// `image` must point to a live `WebCore::NativeImage` that the caller holds a reference to, which this value now
    /// owns.
    pub unsafe fn from_raw(image: *mut margen_paintlist_image) -> Image {
        Image { native: NativePtr::new(image) }
    }

    pub fn size(&self) -> (u32, u32) {
        let native = self.native;
        run(move || {
            let (mut width, mut height) = (0, 0);
            // SAFETY: the image is alive.
            unsafe { margen_paintlist_image_size(native.get(), &mut width, &mut height) };
            (width, height)
        })
    }

    /// Whether any pixel is not fully opaque.
    pub fn has_alpha(&self) -> bool {
        let native = self.native;
        // SAFETY: the image is alive.
        run(move || unsafe { margen_paintlist_image_has_alpha(native.get()) })
    }

    /// The colour (RGBA, unpremultiplied) of an image that is one pixel; `None` for any other image.
    pub fn single_color(&self) -> Option<[u8; 4]> {
        let native = self.native;
        run(move || {
            let mut rgba = [0; 4];
            // SAFETY: the image is alive; four bytes.
            let single = unsafe { margen_paintlist_image_single_color(native.get(), rgba.as_mut_ptr()) };
            single.then_some(rgba)
        })
    }
}

impl Drop for Image {
    fn drop(&mut self) {
        let native = self.native;
        // SAFETY: drops the reference margen_paintlist_image_new returned.
        run(move || unsafe { margen_paintlist_image_free(native.get()) });
    }
}

/// A font as the drawing vocabulary sees it (WebCore's `PaintFont`): a reference to a font the font layer made. The
/// display list keeps the font alive for as long as it draws with it.
#[derive(Debug)]
pub struct PaintFont {
    native: NativePtr,
}

impl PaintFont {
    /// Takes over one reference to the native `WebCore::PaintFont` at `font`.
    ///
    /// # Safety
    /// `font` must point to a live `WebCore::PaintFont` that the caller holds a reference to, which this value now owns.
    pub unsafe fn from_raw(font: *const margen_paintlist_font) -> PaintFont {
        PaintFont { native: NativePtr::from_const(font) }
    }

    /// The native `WebCore::PaintFont`, for the font layer's own calls. The pointer is valid while this value lives.
    pub fn as_raw(&self) -> *const margen_paintlist_font {
        self.native.get()
    }
}

impl Clone for PaintFont {
    fn clone(&self) -> PaintFont {
        let native = self.native;
        // SAFETY: the font is alive; the new reference is dropped in the clone's Drop.
        run(move || unsafe { margen_paintlist_font_ref(native.get()) });
        PaintFont { native }
    }
}

impl Drop for PaintFont {
    fn drop(&mut self) {
        let native = self.native;
        // SAFETY: drops the reference this value owns.
        run(move || unsafe { margen_paintlist_font_deref(native.get()) });
    }
}

/// Drawing text with the engine's fonts ([`fontcore::FontCascade`]): the font to draw a cascade's glyphs with, and a
/// run of text drawn as the engine paints text. Which glyphs and metrics there are is the installed font backend's
/// answer (`textshape::install()` for real fonts); with none, text draws nothing.
pub trait TextPainting {
    /// The primary font as a font to draw with: a graphics context draws glyphs of it, and a display list that
    /// records them keeps it alive.
    fn primary_paint_font(&self) -> PaintFont;

    /// Draws `text` into `context` as the engine paints a run of text (`FontCascade::drawText`): shaped by the shaper
    /// the engine picks, laid out right to left when `rtl` is true, its baseline starting at `origin`, in the
    /// context's fill colour. A recorder records the glyphs; a rasterising context (pixpaint's) draws them. Returns
    /// the run's width.
    fn draw_text(&self, context: &mut dyn GraphicsContext, text: &str, rtl: bool, origin: Point) -> f32;
}

impl TextPainting for fontcore::FontCascade {
    fn primary_paint_font(&self) -> PaintFont {
        let cascade = NativePtr::from_const(self.native_cascade());
        let font = self.in_fonts(move || run(move || NativePtr::from_const(unsafe { margen_paintlist_cascade_primary_paint_font(cascade.get()) })));
        // SAFETY: the shim took a reference for us, which the PaintFont now owns.
        PaintFont { native: font }
    }

    fn draw_text(&self, context: &mut dyn GraphicsContext, text: &str, rtl: bool, origin: Point) -> f32 {
        let cascade = NativePtr::from_const(self.native_cascade());
        let context = context.native_context();
        let text = text.to_owned();
        // SAFETY: the cascade and the context are alive for the call.
        self.in_fonts(move || run(move || unsafe { margen_paintlist_cascade_draw_text(cascade.get(), context.get(), text.as_ptr().cast(), text.len(), rtl, origin.x, origin.y) }))
    }
}

/// A graphics context (WebCore's `GraphicsContext`): the drawing calls the engine makes when it paints. Implemented by
/// [`Recorder`] and [`Bifurcated`].
pub trait GraphicsContext {
    /// The native `WebCore::GraphicsContext`.
    #[doc(hidden)]
    fn native_context(&mut self) -> NativePtr;

    fn save(&mut self) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_save(context.get()) });
    }

    /// Goes back to the state of the matching [`save`](GraphicsContext::save). False, with nothing done, when nothing
    /// was saved.
    fn restore(&mut self) -> bool {
        let context = self.native_context();
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_restore(context.get()) })
    }

    fn translate(&mut self, x: f32, y: f32) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_translate(context.get(), x, y) });
    }

    fn scale(&mut self, x: f32, y: f32) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_scale(context.get(), x, y) });
    }

    fn rotate(&mut self, radians: f32) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_rotate(context.get(), radians) });
    }

    /// Fill colour (sRGB RGBA, 8 bits a channel) for later fills.
    fn set_fill_color(&mut self, rgba: [u8; 4]) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call; four bytes.
        run(move || unsafe { margen_paintlist_set_fill_color(context.get(), rgba.as_ptr()) });
    }

    fn set_fill_gradient(&mut self, gradient: &Gradient) {
        let context = self.native_context();
        let gradient = gradient.native;
        // SAFETY: both are alive for the call; the context takes its own reference to the gradient.
        run(move || unsafe { margen_paintlist_set_fill_gradient(context.get(), gradient.get()) });
    }

    fn set_stroke_color(&mut self, rgba: [u8; 4]) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call; four bytes.
        run(move || unsafe { margen_paintlist_set_stroke_color(context.get(), rgba.as_ptr()) });
    }

    fn set_stroke_thickness(&mut self, thickness: f32) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_set_stroke_thickness(context.get(), thickness) });
    }

    fn set_alpha(&mut self, alpha: f32) {
        let context = self.native_context();
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_set_alpha(context.get(), alpha) });
    }

    /// Fills `rect` with the current fill (colour or gradient).
    fn fill_rect(&mut self, rect: Rect) {
        let context = self.native_context();
        let rect = RawRect::from(rect);
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_fill_rect(context.get(), rect) });
    }

    fn fill_rect_with_color(&mut self, rect: Rect, rgba: [u8; 4]) {
        let context = self.native_context();
        let rect = RawRect::from(rect);
        // SAFETY: the context is alive for the call; four bytes.
        run(move || unsafe { margen_paintlist_fill_rect_with_color(context.get(), rect, rgba.as_ptr()) });
    }

    fn fill_rect_with_gradient(&mut self, rect: Rect, gradient: &Gradient) {
        let context = self.native_context();
        let rect = RawRect::from(rect);
        let gradient = gradient.native;
        // SAFETY: both are alive for the call; a recorder takes its own reference to the gradient.
        run(move || unsafe { margen_paintlist_fill_rect_with_gradient(context.get(), rect, gradient.get()) });
    }

    fn stroke_rect(&mut self, rect: Rect, line_width: f32) {
        let context = self.native_context();
        let rect = RawRect::from(rect);
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_stroke_rect(context.get(), rect, line_width) });
    }

    fn clear_rect(&mut self, rect: Rect) {
        let context = self.native_context();
        let rect = RawRect::from(rect);
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_clear_rect(context.get(), rect) });
    }

    fn fill_path(&mut self, path: &Path) {
        let context = self.native_context();
        let path = path.native;
        // SAFETY: both are alive for the call; a recorder copies the path.
        run(move || unsafe { margen_paintlist_fill_path(context.get(), path.get()) });
    }

    fn stroke_path(&mut self, path: &Path) {
        let context = self.native_context();
        let path = path.native;
        // SAFETY: both are alive for the call; a recorder copies the path.
        run(move || unsafe { margen_paintlist_stroke_path(context.get(), path.get()) });
    }

    fn clip_rect(&mut self, rect: Rect) {
        let context = self.native_context();
        let rect = RawRect::from(rect);
        // SAFETY: the context is alive for the call.
        run(move || unsafe { margen_paintlist_clip_rect(context.get(), rect) });
    }

    fn clip_path(&mut self, path: &Path, even_odd: bool) {
        let context = self.native_context();
        let path = path.native;
        // SAFETY: both are alive for the call; a recorder copies the path.
        run(move || unsafe { margen_paintlist_clip_path(context.get(), path.get(), even_odd) });
    }

    /// Draws the `source` part of `image` into `destination`.
    fn draw_image(&mut self, image: &Image, destination: Rect, source: Rect) {
        let context = self.native_context();
        let image = image.native;
        let (destination, source) = (RawRect::from(destination), RawRect::from(source));
        // SAFETY: both are alive for the call; a recorder takes its own reference to the image.
        run(move || unsafe { margen_paintlist_draw_image(context.get(), image.get(), destination, source) });
    }

    /// Draws `glyphs` of `font`, each followed by its advance (x, y), the first glyph's origin at `anchor`. Shaping text
    /// into glyphs is the font layer's job.
    fn draw_glyphs(&mut self, font: &PaintFont, glyphs: &[u16], advances: &[(f32, f32)], anchor: Point) {
        assert_eq!(glyphs.len(), advances.len(), "one advance per glyph");
        let context = self.native_context();
        let font = font.native;
        let flat: Vec<f32> = advances.iter().flat_map(|&(x, y)| [x, y]).collect();
        let anchor = RawPoint::from(anchor);
        // SAFETY: all are alive for the call; a recorder copies the glyphs and takes a reference to the font.
        run(move || unsafe { margen_paintlist_draw_glyphs(context.get(), font.get(), glyphs.as_ptr(), flat.as_ptr(), glyphs.len(), anchor) });
    }

    /// Draws `list` as the engine does (`GraphicsContext::drawDisplayList`): a context that draws applies its items; a
    /// [`Recorder`] records a single `draw-display-list` item that holds the list. To have a recorder record the items
    /// themselves, use [`DisplayList::replay`]. The engine asks the installed paint backend for the platform's form
    /// controls while drawing a list, so a backend must be installed ([`install_null_backend`], or a rasteriser's).
    fn draw_display_list(&mut self, list: &DisplayList) {
        assert!(has_backend(), "replaying a display list needs a paint backend: call paintlist::install_null_backend() or install a rasteriser first");
        let context = self.native_context();
        let list = list.native;
        // SAFETY: both are alive for the call.
        run(move || unsafe { margen_paintlist_draw_display_list(list.get(), context.get()) });
    }
}

/// A graphics context that records (WebCore's `DisplayList::RecorderImpl`): every drawing call becomes a display list
/// item, with the state changes it depends on.
#[derive(Debug)]
pub struct Recorder {
    native: NativePtr,
}

impl Recorder {
    /// A recorder for a surface of `width` x `height`: the initial clip.
    pub fn new(width: f32, height: f32) -> Recorder {
        // SAFETY: a new object, freed in Drop.
        Recorder { native: run(move || NativePtr::new(unsafe { margen_paintlist_recorder_new(width, height) })) }
    }

    /// The display list recorded so far. The recorder goes on with an empty one.
    pub fn take(&mut self) -> DisplayList {
        let native = self.native;
        // SAFETY: the recorder is alive; the list comes with one reference, dropped in DisplayList's Drop.
        DisplayList { native: run(move || NativePtr::from_const(unsafe { margen_paintlist_recorder_take(native.get()) })) }
    }
}

impl GraphicsContext for Recorder {
    fn native_context(&mut self) -> NativePtr {
        let native = self.native;
        // SAFETY: the recorder is alive; this is the same object seen as its base class.
        run(move || NativePtr::new(unsafe { margen_paintlist_recorder_context(native.get()) }))
    }
}

impl Drop for Recorder {
    fn drop(&mut self) {
        let native = self.native;
        // Unbalanced saves would trip the engine's check that every save was restored.
        let context = self.native_context();
        // SAFETY: made by margen_paintlist_recorder_new, freed once, after its saves are restored.
        run(move || unsafe {
            while margen_paintlist_restore(context.get()) {}
            margen_paintlist_recorder_free(native.get())
        });
    }
}

/// A graphics context that sends every call to two others (WebCore's `BifurcatedGraphicsContext`).
pub struct Bifurcated<'a> {
    native: NativePtr,
    _contexts: core::marker::PhantomData<(&'a mut dyn GraphicsContext, &'a mut dyn GraphicsContext)>,
}

impl<'a> Bifurcated<'a> {
    pub fn new(primary: &'a mut dyn GraphicsContext, secondary: &'a mut dyn GraphicsContext) -> Bifurcated<'a> {
        let (primary, secondary) = (primary.native_context(), secondary.native_context());
        // SAFETY: both contexts outlive this value (the borrow); freed in Drop.
        let native = run(move || NativePtr::new(unsafe { margen_paintlist_bifurcated_new(primary.get(), secondary.get()) }));
        Bifurcated { native, _contexts: core::marker::PhantomData }
    }
}

impl GraphicsContext for Bifurcated<'_> {
    fn native_context(&mut self) -> NativePtr {
        self.native
    }
}

impl Drop for Bifurcated<'_> {
    fn drop(&mut self) {
        let native = self.native;
        // SAFETY: made by margen_paintlist_bifurcated_new, freed once.
        run(move || unsafe { margen_paintlist_bifurcated_free(native.get()) });
    }
}

/// What the text dump of a display list includes besides the drawing items.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TextOptions {
    /// Items that only a platform backend acts on.
    pub platform_operations: bool,
    /// The addresses of the resources (images, gradients, the list itself). For debugging: they change from run to run.
    pub resource_identifiers: bool,
}

impl TextOptions {
    fn bits(self) -> u32 {
        self.platform_operations as u32 | (self.resource_identifiers as u32) << 1
    }
}

/// A recorded display list (WebCore's `DisplayList::DisplayList`): the drawing items in order, each holding what it
/// draws with (paths copied, gradients, images and fonts by reference).
#[derive(Debug)]
pub struct DisplayList {
    native: NativePtr,
}

impl DisplayList {
    pub fn len(&self) -> usize {
        let native = self.native;
        // SAFETY: the list is alive.
        run(move || unsafe { margen_paintlist_display_list_size(native.get()) })
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// The engine's name of item `index`: `fill-rect`, `draw-glyphs`, `set-state` and so on.
    pub fn item_name(&self, index: usize) -> String {
        assert!(index < self.len(), "item {index} of a list of {}", self.len());
        let native = self.native;
        run(move || {
            let mut len = 0;
            // SAFETY: the list is alive and has the item.
            unsafe { take_string(margen_paintlist_display_list_item_name(native.get(), index, &mut len), len) }
        })
    }

    /// The names of all items, in order.
    pub fn item_names(&self) -> Vec<String> {
        (0..self.len()).map(|index| self.item_name(index)).collect()
    }

    /// Item `index` as the engine dumps it, on one line: its name and fields.
    pub fn item_text(&self, index: usize) -> String {
        assert!(index < self.len(), "item {index} of a list of {}", self.len());
        let native = self.native;
        run(move || {
            let mut len = 0;
            // SAFETY: the list is alive and has the item.
            unsafe { take_string(margen_paintlist_display_list_item_text(native.get(), index, 0, &mut len), len) }
        })
    }

    /// Applies each item to `context` in order, relative to the context's current transform. Into a [`Recorder`], this
    /// records the same items again. Needs an installed paint backend, as
    /// [`draw_display_list`](GraphicsContext::draw_display_list) does.
    pub fn replay(&self, context: &mut dyn GraphicsContext) {
        assert!(has_backend(), "replaying a display list needs a paint backend: call paintlist::install_null_backend() or install a rasteriser first");
        let context = context.native_context();
        let list = self.native;
        // SAFETY: both are alive for the call.
        run(move || unsafe { margen_paintlist_replay(list.get(), context.get()) });
    }

    /// The whole list as the engine dumps it (`DisplayList::asText`).
    pub fn to_text(&self, options: TextOptions) -> String {
        let native = self.native;
        let flags = options.bits();
        run(move || {
            let mut len = 0;
            // SAFETY: the list is alive.
            unsafe { take_string(margen_paintlist_display_list_text(native.get(), flags, &mut len), len) }
        })
    }
}

impl Drop for DisplayList {
    fn drop(&mut self) {
        let native = self.native;
        // SAFETY: drops the reference this value owns.
        run(move || unsafe { margen_paintlist_display_list_free(native.get()) });
    }
}

/// A window or an element painted into a display list by [`record`], with the size of the picture.
#[derive(Debug)]
pub struct Recording {
    /// What the target draws, in painting order.
    pub list: DisplayList,
    /// The width of the picture in CSS pixels: the viewport's for a window, the painted box's for an element.
    pub width: f32,
    /// The height of the picture in CSS pixels.
    pub height: f32,
}

/// Why [`record`] gave no display list.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RecordError {
    /// No page painter is installed. This crate holds the display list; walking a laid-out page and drawing it is the
    /// painters' work, in the crate above (`paintcompose`), which installs itself when a program links and sets it up.
    NoPagePainter,
    /// The target is not a window or an element, or it has nothing to paint (no view, or `display: none`).
    NotPaintable,
}

impl core::fmt::Display for RecordError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str(match self {
            RecordError::NoPagePainter => "record needs a page painter: add the paint engine (paintcompose) to the program",
            RecordError::NotPaintable => "the target is not a window or an element with something to paint",
        })
    }
}

impl core::error::Error for RecordError {}

/// Whether a page painter is installed, so that [`record`] can paint. None of this crate's own code installs one.
pub fn has_page_painter() -> bool {
    // SAFETY: no arguments.
    run(|| unsafe { margen_paintlist_has_page_painter() })
}

/// Paints a window or an element into a display list: `record(window_or_element)` of the public API. A window gives
/// its viewport at the current scroll position. An element gives the element alone, without the page behind it: its
/// box and what its descendants draw inside the rectangle of that box joined with the boxes of its positioned
/// descendants. What is drawn outside that rectangle (a shadow, an outline) is cut off. Style and layout are brought
/// up to date first.
///
/// The target is the engine's `EventTarget`, which the DOM crates above hand out; this crate is below the DOM and
/// only passes it to the installed page painter.
///
/// # Safety
///
/// When a page painter is installed, `target` must be null or point to a live window or node of the engine. Without
/// a page painter it is not read, and the call answers [`RecordError::NoPagePainter`]; a null `target` answers
/// [`RecordError::NotPaintable`].
pub unsafe fn record(target: *mut margen_paintlist_target) -> Result<Recording, RecordError> {
    let target = NativePtr::new(target);
    run(move || {
        let mut list = core::ptr::null();
        let (mut width, mut height) = (0.0, 0.0);
        // SAFETY: the caller's contract for `target`; the out-parameters are locals that outlive the call.
        match unsafe { margen_paintlist_record(target.get(), &mut list, &mut width, &mut height) } as u32 {
            MARGEN_PAINTLIST_RECORD_OK => Ok(Recording { list: DisplayList { native: NativePtr::from_const(list) }, width, height }),
            MARGEN_PAINTLIST_RECORD_NO_PAGE_PAINTER => Err(RecordError::NoPagePainter),
            _ => Err(RecordError::NotPaintable),
        }
    })
}
