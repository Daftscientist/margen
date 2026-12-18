//! Helpers shared by the tests: comparing pixels, and writing a surface as a PNG file for people to look at.

#![allow(dead_code)]

use std::path::PathBuf;

/// Asserts that `actual` is `expected` with each channel at most `tolerance` away, naming the pixel on failure.
#[track_caller]
pub fn assert_near(actual: [u8; 4], expected: [u8; 4], tolerance: u8, what: &str) {
    let close = actual.iter().zip(expected.iter()).all(|(a, e)| a.abs_diff(*e) <= tolerance);
    assert!(close, "{what}: got {actual:?}, expected {expected:?} (within {tolerance})");
}

/// Writes `rgba` (`width` x `height`, red, green, blue, alpha, not premultiplied) as a PNG file named `name` in the
/// test output directory (`target/tmp/pixpaint/`) and returns its path. The file is for people to look at; no test
/// reads it back. The PNG is written here, with stored (uncompressed) deflate blocks, so the tests need no encoder.
pub fn write_png(name: &str, width: u32, height: u32, rgba: &[u8]) -> PathBuf {
    assert_eq!(rgba.len(), width as usize * height as usize * 4);
    // Each row starts with its filter type, 0 (none).
    let mut raw = Vec::with_capacity(rgba.len() + height as usize);
    for row in rgba.chunks(width as usize * 4) {
        raw.push(0);
        raw.extend_from_slice(row);
    }
    // A zlib stream of stored blocks of at most 65535 bytes each, then the Adler-32 of the data.
    let mut zlib = vec![0x78, 0x01];
    let blocks: Vec<&[u8]> = raw.chunks(65535).collect();
    for (index, block) in blocks.iter().enumerate() {
        zlib.push((index + 1 == blocks.len()) as u8);
        let length = block.len() as u16;
        zlib.extend_from_slice(&length.to_le_bytes());
        zlib.extend_from_slice(&(!length).to_le_bytes());
        zlib.extend_from_slice(block);
    }
    let (mut a, mut b) = (1u32, 0u32);
    for byte in &raw {
        a = (a + *byte as u32) % 65521;
        b = (b + a) % 65521;
    }
    zlib.extend_from_slice(&((b << 16) | a).to_be_bytes());

    let mut png = b"\x89PNG\r\n\x1a\n".to_vec();
    let mut header = Vec::new();
    header.extend_from_slice(&width.to_be_bytes());
    header.extend_from_slice(&height.to_be_bytes());
    // 8 bits a channel, colour type 6 (RGBA), deflate, adaptive filtering, no interlace.
    header.extend_from_slice(&[8, 6, 0, 0, 0]);
    for (kind, data) in [(b"IHDR", header.as_slice()), (b"IDAT", zlib.as_slice()), (b"IEND", &[][..])] {
        png.extend_from_slice(&(data.len() as u32).to_be_bytes());
        let mut chunk = kind.to_vec();
        chunk.extend_from_slice(data);
        png.extend_from_slice(&chunk);
        png.extend_from_slice(&crc32(&chunk).to_be_bytes());
    }

    let dir = PathBuf::from(env!("CARGO_TARGET_TMPDIR")).join("pixpaint");
    std::fs::create_dir_all(&dir).expect("create the test output directory");
    let path = dir.join(name);
    std::fs::write(&path, png).expect("write the PNG");
    path
}

fn crc32(bytes: &[u8]) -> u32 {
    let mut crc = 0xffff_ffffu32;
    for byte in bytes {
        crc ^= *byte as u32;
        for _ in 0..8 {
            crc = if crc & 1 != 0 { (crc >> 1) ^ 0xedb8_8320 } else { crc >> 1 };
        }
    }
    !crc
}
