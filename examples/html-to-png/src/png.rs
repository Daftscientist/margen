// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! A small PNG writer: 8-bit RGBA pixels to a PNG file, compressed.
//!
//! The Margen crates decode PNG (`imgcodec`) but do not encode it yet, so the example brings its own writer. It is
//! complete but simple: one image data chunk, every row predicted from the row above, and DEFLATE with the fixed
//! code tables. Pictures of pages, which are mostly flat colour, come out at about a hundredth of their raw size.
//!
//! The formats are the PNG specification (W3C), RFC 1950 (zlib) and RFC 1951 (DEFLATE).

/// Encodes `width` x `height` pixels as a PNG file. `rgba` holds the rows top to bottom with no padding, 4 bytes a
/// pixel in the order red, green, blue, alpha, not premultiplied.
///
/// # Panics
/// If `rgba` is not exactly `width * height * 4` bytes long.
pub fn encode(width: u32, height: u32, rgba: &[u8]) -> Vec<u8> {
    let row_length = width as usize * 4;
    assert_eq!(rgba.len(), row_length * height as usize, "{width} x {height} pixels of 4 bytes each");

    // Each row is stored as its difference from the row above (filter type 2, "Up"): on a page most rows repeat the
    // one above, so most bytes become zero.
    let mut filtered = Vec::with_capacity(rgba.len() + height as usize);
    let no_row_above = vec![0u8; row_length];
    let mut above = no_row_above.as_slice();
    for row in rgba.chunks_exact(row_length.max(1)).take(height as usize) {
        filtered.push(2);
        filtered.extend(row.iter().zip(above).map(|(byte, above)| byte.wrapping_sub(*above)));
        above = row;
    }

    let mut header = Vec::with_capacity(13);
    header.extend_from_slice(&width.to_be_bytes());
    header.extend_from_slice(&height.to_be_bytes());
    // 8 bits a channel, colour type 6 (RGBA), DEFLATE, adaptive filtering, not interlaced.
    header.extend_from_slice(&[8, 6, 0, 0, 0]);

    let mut png = b"\x89PNG\r\n\x1a\n".to_vec();
    write_chunk(&mut png, b"IHDR", &header);
    write_chunk(&mut png, b"IDAT", &zlib(&filtered));
    write_chunk(&mut png, b"IEND", &[]);
    png
}

fn write_chunk(png: &mut Vec<u8>, kind: &[u8; 4], data: &[u8]) {
    png.extend_from_slice(&(data.len() as u32).to_be_bytes());
    let start = png.len();
    png.extend_from_slice(kind);
    png.extend_from_slice(data);
    let checksum = crc32(&png[start..]);
    png.extend_from_slice(&checksum.to_be_bytes());
}

/// The CRC-32 of PNG chunks (the one of zip and Ethernet).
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

/// The Adler-32 checksum that ends a zlib stream.
fn adler32(bytes: &[u8]) -> u32 {
    let (mut a, mut b) = (1u32, 0u32);
    // The sums are reduced often enough that they cannot overflow.
    for chunk in bytes.chunks(4096) {
        for byte in chunk {
            a += *byte as u32;
            b += a;
        }
        a %= 65521;
        b %= 65521;
    }
    (b << 16) | a
}

/// `data` as a zlib stream: a two-byte header, the DEFLATE data, and the checksum of the uncompressed bytes.
fn zlib(data: &[u8]) -> Vec<u8> {
    // DEFLATE with a 32K window; the second byte makes the pair a multiple of 31, as the format asks.
    let mut out = vec![0x78, 0x9c];
    deflate(data, &mut out);
    out.extend_from_slice(&adler32(data).to_be_bytes());
    out
}

/// Writes bits to a byte vector, least significant bit first, as DEFLATE packs them.
struct BitWriter<'a> {
    out: &'a mut Vec<u8>,
    pending: u64,
    pending_bits: u32,
}

impl BitWriter<'_> {
    /// Appends the low `count` bits of `bits`, lowest first.
    fn write(&mut self, bits: u32, count: u32) {
        self.pending |= (bits as u64) << self.pending_bits;
        self.pending_bits += count;
        while self.pending_bits >= 8 {
            self.out.push(self.pending as u8);
            self.pending >>= 8;
            self.pending_bits -= 8;
        }
    }

    /// Appends a Huffman code of `length` bits. Codes are defined most significant bit first, so they go in reversed.
    fn write_code(&mut self, code: u32, length: u32) {
        self.write(code.reverse_bits() >> (32 - length), length);
    }

    /// A literal byte or another symbol of the fixed literal/length code (RFC 1951, section 3.2.6).
    fn write_symbol(&mut self, symbol: u32) {
        match symbol {
            0..=143 => self.write_code(0b0011_0000 + symbol, 8),
            144..=255 => self.write_code(0b1_1001_0000 + (symbol - 144), 9),
            256..=279 => self.write_code(symbol - 256, 7),
            _ => self.write_code(0b1100_0000 + (symbol - 280), 8),
        }
    }

    /// "Repeat the `length` bytes that start `distance` bytes back."
    fn write_match(&mut self, length: usize, distance: usize) {
        const LENGTH_BASE: [u16; 29] = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258];
        const LENGTH_EXTRA_BITS: [u8; 29] = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0];
        const DISTANCE_BASE: [u16; 30] =
            [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577];
        const DISTANCE_EXTRA_BITS: [u8; 30] = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13];

        // Each table row covers a range of values: the row's code, then extra bits for the position in the range.
        let row = LENGTH_BASE.iter().rposition(|&base| base as usize <= length).expect("a match is at least 3 bytes long");
        self.write_symbol(257 + row as u32);
        self.write((length - LENGTH_BASE[row] as usize) as u32, LENGTH_EXTRA_BITS[row] as u32);

        let row = DISTANCE_BASE.iter().rposition(|&base| base as usize <= distance).expect("a distance is at least 1");
        self.write_code(row as u32, 5);
        self.write((distance - DISTANCE_BASE[row] as usize) as u32, DISTANCE_EXTRA_BITS[row] as u32);
    }

    /// Pads the last byte with zero bits.
    fn finish(mut self) {
        if self.pending_bits > 0 {
            self.out.push(self.pending as u8);
        }
        self.pending_bits = 0;
    }
}

/// Finds, for a position in the data, the longest run of bytes that already occurred shortly before it.
///
/// It is the classic scheme: a hash table from each three bytes to the latest position they occurred at, and from
/// each position a link to the one before it with the same hash.
struct RepeatFinder<'a> {
    data: &'a [u8],
    /// The most recent position of each hash.
    latest: Vec<u32>,
    /// For each position, modulo the window, the previous position with the same hash.
    earlier: Vec<u32>,
}

impl<'a> RepeatFinder<'a> {
    /// How far back a repeat may start (RFC 1951).
    const WINDOW: usize = 32768;
    const SHORTEST: usize = 3;
    const LONGEST: usize = 258;
    /// How many earlier places are tried at each position. More finds better repeats and takes longer.
    const PLACES_TRIED: usize = 48;
    const HASH_BITS: u32 = 15;
    const NOWHERE: u32 = u32::MAX;

    fn new(data: &'a [u8]) -> RepeatFinder<'a> {
        RepeatFinder { data, latest: vec![Self::NOWHERE; 1 << Self::HASH_BITS], earlier: vec![Self::NOWHERE; Self::WINDOW] }
    }

    fn hash(&self, at: usize) -> usize {
        let three = (self.data[at] as u32) << 16 | (self.data[at + 1] as u32) << 8 | self.data[at + 2] as u32;
        (three.wrapping_mul(0x9e37_79b1) >> (32 - Self::HASH_BITS)) as usize
    }

    /// Notes that the bytes at `at` have been passed, so that later positions can repeat them.
    fn remember(&mut self, at: usize) {
        if at + Self::SHORTEST <= self.data.len() {
            let slot = self.hash(at);
            self.earlier[at % Self::WINDOW] = self.latest[slot];
            self.latest[slot] = at as u32;
        }
    }

    /// The longest repeat for the bytes at `at`, as (length, distance back), if there is one worth writing.
    fn longest_repeat(&self, at: usize) -> Option<(usize, usize)> {
        let longest_possible = Self::LONGEST.min(self.data.len() - at);
        if longest_possible < Self::SHORTEST {
            return None;
        }
        let mut best = None;
        let mut best_length = Self::SHORTEST - 1;
        let mut candidate = self.latest[self.hash(at)];
        for _ in 0..Self::PLACES_TRIED {
            // Links of positions that left the window are overwritten, so a chain can end in a stale one.
            if candidate == Self::NOWHERE || candidate as usize >= at || at - candidate as usize > Self::WINDOW {
                break;
            }
            let start = candidate as usize;
            let length = self.data[start..].iter().zip(&self.data[at..at + longest_possible]).take_while(|(a, b)| a == b).count();
            if length > best_length {
                best_length = length;
                best = Some((length, at - start));
                if length == longest_possible {
                    break;
                }
            }
            let next = self.earlier[start % Self::WINDOW];
            if next != Self::NOWHERE && next as usize >= start {
                break;
            }
            candidate = next;
        }
        best
    }
}

/// Compresses `data` into one DEFLATE block that uses the fixed code tables: each byte is written either as itself
/// or, where the bytes from there on occurred before, as "repeat that many bytes from so far back".
fn deflate(data: &[u8], out: &mut Vec<u8>) {
    let mut finder = RepeatFinder::new(data);
    let mut writer = BitWriter { out, pending: 0, pending_bits: 0 };
    // The last block (1), with the fixed codes (type 01).
    writer.write(1, 1);
    writer.write(1, 2);

    let mut at = 0;
    while at < data.len() {
        match finder.longest_repeat(at) {
            Some((length, distance)) => {
                writer.write_match(length, distance);
                for covered in at..at + length {
                    finder.remember(covered);
                }
                at += length;
            }
            None => {
                writer.write_symbol(data[at] as u32);
                finder.remember(at);
                at += 1;
            }
        }
    }
    // The end-of-block symbol.
    writer.write_symbol(256);
    writer.finish();
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn checksums_match_their_published_test_values() {
        assert_eq!(crc32(b"123456789"), 0xcbf4_3926);
        assert_eq!(adler32(b"Wikipedia"), 0x11e6_0398);
        assert_eq!(crc32(b""), 0);
        assert_eq!(adler32(b""), 1);
    }

    #[test]
    fn a_png_has_the_signature_and_the_three_chunks() {
        let png = encode(2, 1, &[255, 0, 0, 255, 0, 0, 255, 128]);
        assert_eq!(&png[..8], b"\x89PNG\r\n\x1a\n");
        // IHDR: 13 bytes of data, 2 x 1, 8-bit RGBA.
        assert_eq!(&png[8..16], &[0, 0, 0, 13, b'I', b'H', b'D', b'R']);
        assert_eq!(&png[16..29], &[0, 0, 0, 2, 0, 0, 0, 1, 8, 6, 0, 0, 0]);
        assert_eq!(&png[33 + 4..33 + 8], b"IDAT");
        assert_eq!(&png[png.len() - 12..], &[0, 0, 0, 0, b'I', b'E', b'N', b'D', 0xae, 0x42, 0x60, 0x82]);
    }

    #[test]
    fn flat_pictures_compress_well() {
        let pixels: Vec<u8> = std::iter::repeat([250u8, 250, 250, 255]).take(400 * 300).flatten().collect();
        let png = encode(400, 300, &pixels);
        assert!(png.len() < pixels.len() / 100, "{} bytes for {} bytes of pixels", png.len(), pixels.len());
    }
}
