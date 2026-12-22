// SPDX-License-Identifier: MIT OR Apache-2.0
//! See include/margen/fonts.h. Handles are live boxes, exclusively borrowed
//! for mutations. Non-null buffers must be readable for the supplied length.
use super::{bundled, FontList};
use alloc::boxed::Box;
use core::{ptr, slice, str};

#[no_mangle]
pub extern "C" fn margen_fonts_new() -> *mut FontList {
    Box::into_raw(Box::new(FontList::empty()))
}

#[no_mangle]
pub unsafe extern "C" fn margen_fonts_free(list: *mut FontList) {
    if !list.is_null() {
        drop(unsafe { Box::from_raw(list) });
    }
}

#[no_mangle]
pub extern "C" fn margen_fonts_add_bundled(list: Option<&mut FontList>) {
    if let Some(list) = list {
        list.add_bundled();
    }
}

unsafe fn input<'a>(bytes: *const u8, len: usize) -> Option<&'a [u8]> {
    if bytes.is_null() || len == 0 || len > isize::MAX as usize {
        return None;
    }
    Some(unsafe { slice::from_raw_parts(bytes, len) })
}

#[no_mangle]
pub unsafe extern "C" fn margen_fonts_add_bytes(
    list: Option<&mut FontList>,
    bytes: *const u8,
    len: usize,
) -> bool {
    let (Some(list), Some(bytes)) = (list, unsafe { input(bytes, len) }) else {
        return false;
    };
    list.add_bytes(bytes.to_vec());
    true
}

#[no_mangle]
pub extern "C" fn margen_fonts_add_system(list: Option<&mut FontList>) -> usize {
    list.map_or(0, FontList::add_system)
}

unsafe fn path_source(
    list: Option<&mut FontList>,
    path: *const u8,
    len: usize,
    directory: bool,
) -> usize {
    let Some(list) = list else { return 0 };
    let Some(path) = unsafe { input(path, len) }.and_then(|bytes| str::from_utf8(bytes).ok())
    else {
        return 0;
    };
    let Some(service) = margen_platform::installed().and_then(|host| host.fonts()) else {
        return 0;
    };
    if directory {
        list.add_directory(service, path)
    } else {
        list.add_file(service, path)
    }
}

#[no_mangle]
pub unsafe extern "C" fn margen_fonts_add_file(
    list: Option<&mut FontList>,
    path: *const u8,
    len: usize,
) -> usize {
    unsafe { path_source(list, path, len, false) }
}

#[no_mangle]
pub unsafe extern "C" fn margen_fonts_add_directory(
    list: Option<&mut FontList>,
    path: *const u8,
    len: usize,
) -> usize {
    unsafe { path_source(list, path, len, true) }
}

#[no_mangle]
pub extern "C" fn margen_fonts_count(list: Option<&FontList>) -> usize {
    list.map_or_else(|| bundled().count(), FontList::len)
}

#[no_mangle]
pub extern "C" fn margen_fonts_get(
    list: Option<&FontList>,
    position: usize,
    length: Option<&mut usize>,
    face: Option<&mut i64>,
    named_only: Option<&mut bool>,
) -> *const u8 {
    let (Some(length), Some(face), Some(named_only)) = (length, face, named_only) else {
        return ptr::null();
    };
    let bytes = if let Some(list) = list {
        let Some(entry) = list.0.get(position) else {
            return ptr::null();
        };
        *face = entry.index.map_or(-1, i64::from);
        *named_only = entry.named_only;
        entry.data.bytes()
    } else {
        let Some((bytes, reference)) = bundled().nth(position) else {
            return ptr::null();
        };
        *face = 0;
        *named_only = reference;
        bytes
    };
    *length = bytes.len();
    bytes.as_ptr()
}

#[cfg(test)]
mod tests {
    use super::*;
    use alloc::vec;
    use core::sync::atomic::{AtomicUsize, Ordering};
    use margen_platform::{FontData, FontFace, FontStyle, Fonts};

    struct Catalogue(AtomicUsize);

    impl Fonts for Catalogue {
        fn faces(&self) -> alloc::vec::Vec<FontFace> {
            let face = |locator: &str, index| FontFace {
                family: "Test".into(),
                weight: 400,
                style: FontStyle::Normal,
                stretch: 100,
                index,
                locator: locator.into(),
            };
            vec![
                face("dir/sub/b.ttc", 1),
                face("directory/c.ttf", 0),
                face("dir/gone.ttf", 0),
                face("dir/a.ttf", 0),
                face("dir/sub/b.ttc", 0),
            ]
        }

        fn load(&self, face: &FontFace) -> Option<FontData> {
            self.0.fetch_add(1, Ordering::Relaxed);
            if face.locator == "dir/gone.ttf" {
                return None;
            }
            Some(FontData::new(face.locator.clone().into_bytes()))
        }
    }

    #[test]
    fn file_and_directory_sources_are_ordered_and_scoped() {
        let service = Catalogue(AtomicUsize::new(0));
        let mut list = FontList::empty();
        assert_eq!(list.add_file(&service, "directory/c.ttf"), 1);
        assert_eq!(list.add_directory(&service, "dir"), 3);
        assert_eq!(service.0.load(Ordering::Relaxed), 4);
        assert_eq!(list.0[0].data.bytes(), b"directory/c.ttf");
        assert_eq!(list.0[1].data.bytes(), b"dir/a.ttf");
        assert_eq!(list.0[2].data.bytes(), b"dir/sub/b.ttc");
        assert_eq!(list.0[2].index, Some(0));
        assert_eq!(list.0[3].index, Some(1));
        assert_eq!(list.add_directory(&service, ""), 0);
        assert_eq!(list.add_file(&service, "dir"), 0);
    }

    #[test]
    fn c_builder_copies_bytes_and_preserves_bundle_position() {
        let mut list = Box::new(FontList::empty());
        let mut data = [1u8, 2, 3];
        unsafe {
            assert!(margen_fonts_add_bytes(
                Some(&mut list),
                data.as_ptr(),
                data.len()
            ));
            assert!(!margen_fonts_add_bytes(Some(&mut list), ptr::null(), 3));
        }
        data.fill(0);
        margen_fonts_add_bundled(Some(&mut list));
        assert_eq!(
            margen_fonts_count(Some(&list)),
            1 + margen_fonts_count(None)
        );
        let (mut length, mut index, mut named) = (0, 0, true);
        let bytes = margen_fonts_get(
            Some(&list),
            0,
            Some(&mut length),
            Some(&mut index),
            Some(&mut named),
        );
        assert_eq!(unsafe { slice::from_raw_parts(bytes, length) }, &[1, 2, 3]);
        assert_eq!((index, named), (-1, false));
        assert_eq!(list.0[1].data.bytes(), crate::BUNDLED[0]);
        assert!(list.0.last().unwrap().named_only);
        unsafe { margen_fonts_free(Box::into_raw(list)) };
    }
}
