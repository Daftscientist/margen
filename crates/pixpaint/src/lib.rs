//! WebKit's Skia paint backend: the code that turns drawing calls into pixels on the CPU. It is the rasteriser behind
//! [`paintlist`]'s drawing vocabulary: the raster graphics context (`GraphicsContextSkia`), image buffers, paths,
//! gradients, patterns, drawable images, filter appliers and form controls, all installed into paintlist's paint
//! backend registry as `SkiaPaintBackend`.
//!
//! A [`Surface`] is a raster image buffer and the graphics context that draws into it. It implements
//! [`paintlist::GraphicsContext`], so the same calls that record a display list draw pixels here, and a recorded
//! [`paintlist::DisplayList`] can be replayed into it. [`Surface::pixels`] reads the result back.
//!
//! ```
//! use gfxtypes::Rect;
//! use paintlist::{GraphicsContext, Recorder};
//! let mut recorder = Recorder::new(20.0, 20.0);
//! recorder.fill_rect_with_color(Rect::new(5.0, 5.0, 10.0, 10.0), [255, 0, 0, 255]);
//! let list = recorder.take();
//!
//! let mut surface = pixpaint::Surface::new(20, 20).expect("a 20 x 20 surface");
//! list.replay(&mut surface);
//! assert_eq!(surface.pixel(10, 10), [255, 0, 0, 255]);
//! assert_eq!(surface.pixel(2, 2), [0, 0, 0, 0]);
//! ```
//!
//! Every answer comes from the engine's own C++: a surface is what `ImageBuffer::create` gives with the Skia backend
//! installed, and its pixels are what `ImageBuffer::getPixelBuffer` reads.

use margen_wtf::engine::{run, NativePtr};
use paintlist::{GraphicsContext, Image};

// The native code calls WTF, the value types, the drawing vocabulary, the font layer and Skia. Rust links a crate's
// native library only when this crate names the crate, so name each one.
extern crate gfxtypes;
extern crate margen_skia;
extern crate margen_wtf;
extern crate textshape;

extern "C" {
    fn margen_pixpaint_install() -> bool;
    fn margen_pixpaint_is_installed() -> bool;
    fn margen_pixpaint_surface_new(width: u32, height: u32) -> *mut std::ffi::c_void;
    fn margen_pixpaint_surface_free(surface: *mut std::ffi::c_void);
    fn margen_pixpaint_surface_context(surface: *mut std::ffi::c_void) -> *mut std::ffi::c_void;
    fn margen_pixpaint_surface_read_rgba(surface: *const std::ffi::c_void, rgba: *mut u8, length: usize) -> bool;
    fn margen_pixpaint_surface_size(surface: *const std::ffi::c_void, width: *mut u32, height: *mut u32);
    fn margen_pixpaint_image_new(width: u32, height: u32, bgra: *const u8, length: usize, premultiplied: bool) -> *mut std::ffi::c_void;
}

/// Installs the Skia paint backend as the process's paint backend. Returns whether it is the installed backend
/// afterwards: false when another backend (such as [`paintlist::install_null_backend`]'s) was installed first, which
/// the registry keeps for the life of the process. Calling it again does nothing.
///
/// A program that links this crate installs the backend when it starts; calling `install` (which every
/// [`Surface::new`] does) makes sure the linker keeps it.
pub fn install() -> bool {
    // SAFETY: no arguments; runs on the engine thread.
    run(|| unsafe { margen_pixpaint_install() })
}

/// Whether the Skia backend is the installed paint backend.
pub fn is_installed() -> bool {
    // SAFETY: no arguments; runs on the engine thread.
    run(|| unsafe { margen_pixpaint_is_installed() })
}

/// A raster surface: an unaccelerated Skia image buffer in sRGB, starting transparent black, and the graphics context
/// (`GraphicsContextSkia`) that draws into it.
#[derive(Debug)]
pub struct Surface {
    native: NativePtr,
}

impl Surface {
    /// A surface of `width` x `height` pixels. `None` when either is zero or the buffer would be too large. Installs
    /// the Skia backend first, and panics if another backend was installed before it.
    pub fn new(width: u32, height: u32) -> Option<Surface> {
        assert!(install(), "pixpaint::Surface needs the Skia paint backend, but another paint backend was installed first");
        if width == 0 || height == 0 {
            return None;
        }
        // SAFETY: a new object with one reference, dropped in Drop.
        let native = run(move || NativePtr::new(unsafe { margen_pixpaint_surface_new(width, height) }));
        if native.is_null() {
            return None;
        }
        Some(Surface { native })
    }

    /// The size in pixels.
    pub fn size(&self) -> (u32, u32) {
        let native = self.native;
        run(move || {
            let (mut width, mut height) = (0, 0);
            // SAFETY: the surface is alive.
            unsafe { margen_pixpaint_surface_size(native.get(), &mut width, &mut height) };
            (width, height)
        })
    }

    /// The pixels, rows top to bottom with no padding, 4 bytes each in the order red, green, blue, alpha, not
    /// premultiplied, in sRGB.
    pub fn pixels(&self) -> Vec<u8> {
        let (width, height) = self.size();
        let mut rgba = vec![0u8; width as usize * height as usize * 4];
        let native = self.native;
        let (pointer, length) = (rgba.as_mut_ptr() as usize, rgba.len());
        // SAFETY: the surface is alive and the buffer has exactly the length the call checks for; the call returns
        // before `rgba` is used again.
        let read = run(move || unsafe { margen_pixpaint_surface_read_rgba(native.get(), pointer as *mut u8, length) });
        assert!(read, "reading the surface's pixels");
        rgba
    }

    /// The pixel at (`x`, `y`) as red, green, blue, alpha, not premultiplied. For many pixels, read
    /// [`pixels`](Surface::pixels) once.
    pub fn pixel(&self, x: u32, y: u32) -> [u8; 4] {
        let (width, height) = self.size();
        assert!(x < width && y < height, "pixel ({x}, {y}) of a {width} x {height} surface");
        let at = (y as usize * width as usize + x as usize) * 4;
        let pixels = self.pixels();
        [pixels[at], pixels[at + 1], pixels[at + 2], pixels[at + 3]]
    }
}

impl GraphicsContext for Surface {
    fn native_context(&mut self) -> NativePtr {
        let native = self.native;
        // SAFETY: the surface is alive; the context lives as long as the buffer.
        run(move || NativePtr::new(unsafe { margen_pixpaint_surface_context(native.get()) }))
    }
}

impl Drop for Surface {
    fn drop(&mut self) {
        let native = self.native;
        // SAFETY: made by margen_pixpaint_surface_new, freed once (its saves restored first).
        run(move || unsafe { margen_pixpaint_surface_free(native.get()) });
    }
}

/// An image the Skia backend draws, made from `width` x `height` pixels: rows top to bottom with no padding, 4 bytes
/// each in the order blue, green, red, alpha, in sRGB (the layout image decoders produce, such as `imgcodec`'s
/// frames). The pixels are copied; the backend wraps them as it wraps a frame the engine decoded itself. `None` when
/// `bgra` is not exactly that long or either size is zero. Installs the Skia backend first, like [`Surface::new`].
///
/// An image a host wraps with [`paintlist::Image::from_bgra`] is not one of the backend's, and Skia contexts do not
/// draw it.
pub fn image_from_bgra(width: u32, height: u32, bgra: &[u8], premultiplied: bool) -> Option<Image> {
    assert!(install(), "pixpaint::image_from_bgra needs the Skia paint backend, but another paint backend was installed first");
    let (pointer, length) = (bgra.as_ptr() as usize, bgra.len());
    // SAFETY: the bytes are read during the call, and copied.
    let native = run(move || NativePtr::new(unsafe { margen_pixpaint_image_new(width, height, pointer as *const u8, length, premultiplied) }));
    if native.is_null() {
        return None;
    }
    // SAFETY: the image comes with one reference, which the Image now owns.
    Some(unsafe { Image::from_raw(native.get()) })
}
