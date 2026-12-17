//! WebKit's image decoders: PNG, JPEG, GIF, WebP, BMP and ICO/CUR files to plain 32-bit pixels.
//!
//! A [`Decoder`] is WebKit's own `ImageDecoder`, chosen by the file's signature, so every answer (the size, the
//! number of frames, how long each frame shows, how often an animation loops, the EXIF orientation, the pixels) is
//! the one the engine uses when it shows the image. Nothing here draws: a decoded [`Frame`] is a pixel array, and
//! turning it into something drawable is a paint backend's job. Nothing here reads files or the network either; the
//! caller passes the bytes.
//!
//! ```no_run
//! let bytes = std::fs::read("picture.png").unwrap();
//! let mut decoder = imgcodec::Decoder::new(&bytes).expect("a supported image format");
//! let (width, height) = decoder.size().expect("the header was readable");
//! let frame = decoder.decode_frame(0).expect("the first frame decodes");
//! assert_eq!((frame.width, frame.height), (width, height));
//! let [blue, green, red, alpha] = frame.pixel(0, 0);
//! # let _ = (blue, green, red, alpha);
//! ```
//!
//! Data can also arrive in pieces, as it does from the network: create the decoder with what has arrived and
//! `all_data_received: false` ([`Decoder::with_options`]), then call [`Decoder::set_data`] with the whole file so far
//! each time more arrives. The size is known as soon as the header is in ([`Status::SizeAvailable`]), well before
//! the pixels.

use std::cell::Cell;
use std::marker::PhantomData;
use std::os::raw::c_char;
use std::time::Duration;

use margen_wtf::engine::{self, NativePtr};

#[repr(C)]
struct NativeDecoder {
    _private: [u8; 0],
}

#[repr(C)]
struct NativeFrame {
    _private: [u8; 0],
}

extern "C" {
    fn margen_imgcodec_decoder_new(bytes: *const u8, len: usize, all_data_received: bool, premultiply_alpha: bool, apply_color_profiles: bool) -> *mut NativeDecoder;
    fn margen_imgcodec_decoder_free(decoder: *mut NativeDecoder);
    fn margen_imgcodec_decoder_set_data(decoder: *mut NativeDecoder, bytes: *const u8, len: usize, all_data_received: bool);
    fn margen_imgcodec_decoder_status(decoder: *const NativeDecoder) -> i32;
    fn margen_imgcodec_decoder_size(decoder: *const NativeDecoder, width: *mut i32, height: *mut i32);
    fn margen_imgcodec_decoder_frame_count(decoder: *const NativeDecoder) -> usize;
    fn margen_imgcodec_decoder_repetition_count(decoder: *const NativeDecoder) -> i32;
    fn margen_imgcodec_decoder_filename_extension(decoder: *const NativeDecoder, len: *mut usize) -> *mut c_char;
    fn margen_imgcodec_string_free(string: *mut c_char);
    fn margen_imgcodec_decoder_hot_spot(decoder: *const NativeDecoder, x: *mut i32, y: *mut i32) -> bool;
    fn margen_imgcodec_decoder_frame_size(decoder: *const NativeDecoder, index: usize, width: *mut i32, height: *mut i32);
    fn margen_imgcodec_decoder_frame_is_complete(decoder: *const NativeDecoder, index: usize) -> bool;
    fn margen_imgcodec_decoder_frame_has_alpha(decoder: *const NativeDecoder, index: usize) -> bool;
    fn margen_imgcodec_decoder_frame_duration(decoder: *const NativeDecoder, index: usize) -> f64;
    fn margen_imgcodec_decoder_frame_orientation(decoder: *const NativeDecoder, index: usize) -> i32;
    fn margen_imgcodec_decoder_decode_frame(decoder: *mut NativeDecoder, index: usize) -> *mut NativeFrame;
    fn margen_imgcodec_frame_pixels(frame: *const NativeFrame, len: *mut usize, width: *mut i32, height: *mut i32, premultiplied: *mut bool) -> *const u8;
    fn margen_imgcodec_frame_free(frame: *mut NativeFrame);
}

/// How far the decoder got with the data it has (the engine's `EncodedDataStatus`).
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum Status {
    /// The data is not a valid image of the format its signature named.
    Error,
    /// Nothing is known yet.
    Unknown,
    /// The format is known, the size is not yet.
    TypeAvailable,
    /// The header has been read: the size is known.
    SizeAvailable,
    /// All the data has been received.
    Complete,
}

impl Status {
    fn from_native(value: i32) -> Status {
        match value {
            0 => Status::Error,
            1 => Status::Unknown,
            2 => Status::TypeAvailable,
            3 => Status::SizeAvailable,
            4 => Status::Complete,
            other => panic!("unknown EncodedDataStatus {other}"),
        }
    }
}

/// How many times an animation plays (the engine's `RepetitionCount`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Repetition {
    /// A still image.
    None,
    /// Loops forever.
    Infinite,
    /// Plays this many times. A GIF without a loop extension plays once (`Count(1)`).
    Count(u32),
}

/// The EXIF orientation of a frame: how the stored pixels must be turned to show the picture upright.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Orientation {
    /// 1: the pixels are upright.
    TopLeft,
    /// 2: mirrored left to right.
    TopRight,
    /// 3: turned 180 degrees.
    BottomRight,
    /// 4: mirrored top to bottom.
    BottomLeft,
    /// 5: mirrored along the main diagonal.
    LeftTop,
    /// 6: must be turned 90 degrees clockwise.
    RightTop,
    /// 7: mirrored along the other diagonal.
    RightBottom,
    /// 8: must be turned 90 degrees counter-clockwise.
    LeftBottom,
}

impl Orientation {
    fn from_native(value: i32) -> Orientation {
        match value {
            // 0 ("take it from the image") is what the engine asks for, never what a decoder answers; treat it as upright.
            0 | 1 => Orientation::TopLeft,
            2 => Orientation::TopRight,
            3 => Orientation::BottomRight,
            4 => Orientation::BottomLeft,
            5 => Orientation::LeftTop,
            6 => Orientation::RightTop,
            7 => Orientation::RightBottom,
            8 => Orientation::LeftBottom,
            other => panic!("unknown image orientation {other}"),
        }
    }

    /// The EXIF value, 1 to 8.
    pub fn exif_value(self) -> u8 {
        self as u8 + 1
    }
}

/// How the decoder treats alpha and colour profiles. The default is the engine's default for images on a page:
/// premultiplied alpha, embedded colour profiles applied (converted to sRGB).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Options {
    /// Give pixels with their colour channels multiplied by alpha.
    pub premultiply_alpha: bool,
    /// Convert pixels with an embedded ICC profile (PNG, JPEG) to sRGB, and apply PNG gamma.
    pub apply_color_profiles: bool,
}

impl Default for Options {
    fn default() -> Self {
        Options { premultiply_alpha: true, apply_color_profiles: true }
    }
}

/// One decoded frame, copied out of the decoder.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Frame {
    pub width: u32,
    pub height: u32,
    /// Whether the colour channels are multiplied by alpha.
    pub premultiplied: bool,
    /// `width * height` pixels, rows top to bottom with no padding, 4 bytes each in the order blue, green, red, alpha
    /// (the engine's 32-bit ARGB words written little-endian), in sRGB.
    pub bgra: Vec<u8>,
}

impl Frame {
    /// The pixel at (`x`, `y`) as `[blue, green, red, alpha]`.
    pub fn pixel(&self, x: u32, y: u32) -> [u8; 4] {
        assert!(x < self.width && y < self.height, "({x}, {y}) is outside the {}x{} frame", self.width, self.height);
        let at = ((y * self.width + x) * 4) as usize;
        self.bgra[at..at + 4].try_into().unwrap()
    }
}

/// What a file's header says, without decoding any pixels ([`probe`]).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Info {
    /// The usual file name extension of the format: `png`, `jpg`, `gif`, `webp`, `bmp` or `ico`.
    pub extension: String,
    pub width: u32,
    pub height: u32,
}

/// Reads the size of an image from its first bytes (as many as have arrived; the whole file is fine too). Returns
/// `None` when the format is not one the decoders know or the header is not complete or not valid.
pub fn probe(bytes: &[u8]) -> Option<Info> {
    let decoder = Decoder::with_options(bytes, false, Options::default())?;
    let (width, height) = decoder.size()?;
    Some(Info { extension: decoder.filename_extension(), width, height })
}

/// An image decoder for one file: WebKit's `ImageDecoder` for the format its signature names.
///
/// Its native calls run on the process's [engine thread](margen_wtf::engine), like every Margen crate's, so a program
/// can decode images next to the other crates' work and from any thread.
pub struct Decoder {
    /// Used only on the engine thread, inside `engine::run` jobs, so the handle can move between threads (`Send`).
    raw: NativePtr,
    /// Not `Sync`: calls on one decoder are serialized through `&mut self` or by the caller, as the decoder's own
    /// state (the data received so far) expects.
    _not_sync: PhantomData<Cell<()>>,
}

impl Decoder {
    /// A decoder for a complete file, with the default [`Options`]. Returns `None` when no decoder recognises the
    /// signature (including inputs shorter than 14 bytes, the length of the longest signature).
    pub fn new(bytes: &[u8]) -> Option<Decoder> {
        Decoder::with_options(bytes, true, Options::default())
    }

    /// A decoder for the bytes received so far; `all_data_received` says whether that is the whole file.
    pub fn with_options(bytes: &[u8], all_data_received: bool, options: Options) -> Option<Decoder> {
        let raw = engine::run(|| {
            // SAFETY: `bytes` is valid for the call; the decoder copies what it keeps.
            NativePtr::new(unsafe {
                margen_imgcodec_decoder_new(bytes.as_ptr(), bytes.len(), all_data_received, options.premultiply_alpha, options.apply_color_profiles)
            })
        });
        (!raw.is_null()).then_some(Decoder { raw, _not_sync: PhantomData })
    }

    /// Runs `call` with the native decoder on the engine thread.
    fn with<T: Send>(&self, call: impl FnOnce(*mut NativeDecoder) -> T + Send) -> T {
        let raw = self.raw;
        engine::run(move || call(raw.get()))
    }

    /// Gives the decoder the whole file received so far (not only the new bytes).
    pub fn set_data(&mut self, bytes: &[u8], all_data_received: bool) {
        // SAFETY (this and every call below): the decoder is alive for as long as `self`; out-parameters are writable.
        self.with(|decoder| unsafe { margen_imgcodec_decoder_set_data(decoder, bytes.as_ptr(), bytes.len(), all_data_received) })
    }

    pub fn status(&self) -> Status {
        Status::from_native(self.with(|decoder| unsafe { margen_imgcodec_decoder_status(decoder) }))
    }

    /// The image's size in pixels, once the header has been read.
    pub fn size(&self) -> Option<(u32, u32)> {
        let (width, height) = self.with(|decoder| {
            let (mut width, mut height) = (0, 0);
            unsafe { margen_imgcodec_decoder_size(decoder, &mut width, &mut height) };
            (width, height)
        });
        (width > 0 && height > 0).then(|| (width as u32, height as u32))
    }

    /// The number of frames found in the data so far. For GIF and animated WebP this reads the data up to the end.
    pub fn frame_count(&self) -> usize {
        self.with(|decoder| unsafe { margen_imgcodec_decoder_frame_count(decoder) })
    }

    pub fn repetition(&self) -> Repetition {
        match self.with(|decoder| unsafe { margen_imgcodec_decoder_repetition_count(decoder) }) {
            0 => Repetition::None,
            -1 => Repetition::Infinite,
            count if count > 0 => Repetition::Count(count as u32),
            other => panic!("unknown repetition count {other}"),
        }
    }

    /// The usual file name extension of the format: `png`, `jpg`, `gif`, `webp`, `bmp` or `ico`.
    pub fn filename_extension(&self) -> String {
        self.with(|decoder| unsafe {
            let mut len = 0;
            let raw = margen_imgcodec_decoder_filename_extension(decoder, &mut len);
            let text = String::from_utf8_lossy(std::slice::from_raw_parts(raw as *const u8, len)).into_owned();
            margen_imgcodec_string_free(raw);
            text
        })
    }

    /// The hot spot of a cursor (CUR) file, from the frame the decoder would show; `None` for other formats.
    pub fn hot_spot(&self) -> Option<(i32, i32)> {
        self.with(|decoder| {
            let (mut x, mut y) = (0, 0);
            unsafe { margen_imgcodec_decoder_hot_spot(decoder, &mut x, &mut y) }.then_some((x, y))
        })
    }

    /// The size of one frame. It differs from [`Decoder::size`] only for ICO and CUR files, whose frames are the
    /// icon's sizes.
    pub fn frame_size(&self, index: usize) -> (u32, u32) {
        let (width, height) = self.with(|decoder| {
            let (mut width, mut height) = (0, 0);
            unsafe { margen_imgcodec_decoder_frame_size(decoder, index, &mut width, &mut height) };
            (width, height)
        });
        (width.max(0) as u32, height.max(0) as u32)
    }

    /// Whether the frame has been decoded completely.
    pub fn frame_is_complete(&self, index: usize) -> bool {
        self.with(|decoder| unsafe { margen_imgcodec_decoder_frame_is_complete(decoder, index) })
    }

    /// Whether the frame may have transparent pixels (`true` until it has been decoded completely).
    pub fn frame_has_alpha(&self, index: usize) -> bool {
        self.with(|decoder| unsafe { margen_imgcodec_decoder_frame_has_alpha(decoder, index) })
    }

    /// How long the frame is shown. As in the engine (and other browsers), a duration of 10 ms or less counts as
    /// 100 ms, and a frame that is not completely decoded yet has no duration.
    pub fn frame_duration(&self, index: usize) -> Duration {
        Duration::from_secs_f64(self.with(|decoder| unsafe { margen_imgcodec_decoder_frame_duration(decoder, index) }))
    }

    pub fn frame_orientation(&self, index: usize) -> Orientation {
        Orientation::from_native(self.with(|decoder| unsafe { margen_imgcodec_decoder_frame_orientation(decoder, index) }))
    }

    /// Decodes the frame as far as the data allows and copies its pixels out. For GIF and animated WebP a frame is
    /// the whole picture at that point of the animation (earlier frames composited under it). Returns `None` when
    /// there is nothing to show yet or the data is not valid.
    pub fn decode_frame(&mut self, index: usize) -> Option<Frame> {
        self.with(|decoder| unsafe {
            let raw = margen_imgcodec_decoder_decode_frame(decoder, index);
            if raw.is_null() {
                return None;
            }
            let (mut len, mut width, mut height, mut premultiplied) = (0, 0, 0, false);
            let pixels = margen_imgcodec_frame_pixels(raw, &mut len, &mut width, &mut height, &mut premultiplied);
            // The engine's pixels are ARGB words in native byte order; written out little-endian they are B, G, R, A.
            let words = std::slice::from_raw_parts(pixels, len);
            let bgra = if cfg!(target_endian = "little") {
                words.to_vec()
            } else {
                words.chunks_exact(4).flat_map(|word| u32::from_ne_bytes(word.try_into().unwrap()).to_le_bytes()).collect()
            };
            margen_imgcodec_frame_free(raw);
            assert_eq!(len, width as usize * height as usize * 4, "a decoded frame holds 4 bytes per pixel");
            Some(Frame { width: width as u32, height: height as u32, premultiplied, bgra })
        })
    }
}

impl Drop for Decoder {
    fn drop(&mut self) {
        self.with(|decoder| unsafe { margen_imgcodec_decoder_free(decoder) })
    }
}
