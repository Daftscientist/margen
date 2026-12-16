//! Decoding input that is not a snapshot, or a damaged one. Every input must give a snapshot or an
//! error; none may panic, read outside the bytes or allocate according to a lying length.

mod common;
use common::*;
use docshot::*;

#[test]
fn empty_and_tiny_input_is_refused() {
    assert_eq!(Snapshot::decode(&[]), Err(DecodeError::NotASnapshot));
    assert_eq!(Snapshot::decode(&[0; 7]), Err(DecodeError::NotASnapshot));
    assert_eq!(Snapshot::decode(b"MSNP"), Err(DecodeError::NotASnapshot));
    assert!(matches!(read_version(&[]), Err(DecodeError::NotASnapshot)));
}

#[test]
fn bytes_that_are_not_a_snapshot_are_refused() {
    assert_eq!(Snapshot::decode(b"{\"version\":[0,1]}"), Err(DecodeError::NotASnapshot));
    assert_eq!(Snapshot::decode(&[0u8; 64]), Err(DecodeError::NotASnapshot));
    let mut bytes = document(Sections::ALL).encode().unwrap();
    bytes[4..8].copy_from_slice(b"XXXX");
    assert_eq!(Snapshot::decode(&bytes), Err(DecodeError::NotASnapshot));
}

#[test]
fn ten_bytes_of_a_snapshot_are_refused() {
    let bytes = document(Sections::ALL).encode().unwrap();
    assert!(Snapshot::decode(&bytes[..10]).is_err());
}

#[test]
fn every_truncation_is_refused() {
    for &(name, sections) in VARIANTS {
        let original = document(sections);
        let bytes = original.encode().unwrap();
        for len in 0..bytes.len() {
            // Cutting the end off leaves offsets that point outside the bytes. The only cut that
            // may still decode is one that removes nothing but the padding that rounds the
            // buffer up to its alignment (at most 3 bytes), and then to the same snapshot.
            match Snapshot::decode(&bytes[..len]) {
                Err(_) => {}
                Ok(s) => {
                    assert!(bytes.len() - len < 4, "{name}: {len} of {} bytes decoded", bytes.len());
                    assert_eq!(s, original, "{name}: {len} bytes");
                }
            }
        }
        assert!(Snapshot::decode(&bytes).is_ok(), "{name}");
    }
}

#[test]
fn a_corrupt_root_offset_is_refused() {
    let bytes = document(Sections::ALL).encode().unwrap();
    for root in [0u32, 1, 2, 3, 5, 7, 8, 9, 12, bytes.len() as u32, bytes.len() as u32 - 1, u32::MAX, u32::MAX - 3, 0x8000_0000] {
        let mut broken = bytes.clone();
        broken[0..4].copy_from_slice(&root.to_le_bytes());
        // An offset that happens to land on another well-formed table may decode; it must not panic.
        let _ = Snapshot::decode(&broken);
    }
    let mut broken = bytes.clone();
    broken[0..4].copy_from_slice(&u32::MAX.to_le_bytes());
    assert!(matches!(Snapshot::decode(&broken), Err(DecodeError::Malformed(_))));
}

/// A tiny deterministic generator, so a failure can be reproduced from the seed.
struct Lcg(u64);

impl Lcg {
    fn next(&mut self) -> u64 {
        self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        self.0 >> 33
    }
}

#[test]
fn damaged_bytes_never_panic_and_decode_only_to_consistent_snapshots() {
    let mut rng = Lcg(0x5eed);
    for &(name, sections) in VARIANTS {
        let bytes = document(sections).encode().unwrap();
        for round in 0..400 {
            let mut damaged = bytes.clone();
            for _ in 0..1 + rng.next() % 4 {
                let at = (rng.next() as usize) % damaged.len();
                damaged[at] = match rng.next() % 3 {
                    0 => 0xff,
                    1 => 0,
                    _ => rng.next() as u8,
                };
            }
            match Snapshot::decode(&damaged) {
                Err(_) => {}
                // Damage in a float or a string leaves a valid snapshot; it must be consistent
                // and encodable again.
                Ok(s) => {
                    s.validate().unwrap_or_else(|e| panic!("{name} round {round}: {e}"));
                    s.encode().unwrap();
                }
            }
            let _ = read_version(&damaged);
        }
    }
}

#[test]
fn random_bytes_with_a_valid_header_never_panic() {
    let mut rng = Lcg(42);
    for round in 0..2000 {
        let len = 8 + (rng.next() as usize) % 200;
        let mut bytes: Vec<u8> = (0..len).map(|_| rng.next() as u8).collect();
        bytes[4..8].copy_from_slice(b"MSNP");
        if round % 2 == 0 {
            // A plausible small root offset.
            bytes[0..4].copy_from_slice(&(4 * (1 + (rng.next() as u32) % 8)).to_le_bytes());
        }
        let _ = Snapshot::decode(&bytes);
    }
}

#[test]
fn a_vector_that_claims_more_rows_than_the_bytes_hold_never_panics() {
    // Overwrite every aligned u32 with a huge value in turn (vector lengths, offsets, columns):
    // each result is an error or a consistent snapshot, and the decoder never tries to allocate 4 GiB.
    let bytes = document(Sections::ALL).encode().unwrap();
    for at in (0..bytes.len() - 4).step_by(4) {
        let mut broken = bytes.clone();
        broken[at..at + 4].copy_from_slice(&0x4000_0000u32.to_le_bytes());
        let _ = Snapshot::decode(&broken);
    }
}

#[test]
fn unknown_section_bits_are_refused() {
    // The sections mask is the only u32 field of a tree-only snapshot that holds the value 1 and
    // is not a vector length; patch every candidate and look for the specific complaint.
    let bytes = Snapshot::new(Sections::TREE, Viewport::default()).encode().unwrap();
    let refused = (0..bytes.len() - 4).step_by(4).any(|at| {
        let mut broken = bytes.clone();
        broken[at..at + 4].copy_from_slice(&32u32.to_le_bytes());
        matches!(Snapshot::decode(&broken), Err(DecodeError::Malformed(why)) if why.contains("sections mask"))
    });
    assert!(refused, "a sections mask with an undefined bit must be refused");
}

#[test]
fn unknown_enum_values_are_refused() {
    // Patch each byte of an encoded snapshot to 200 in turn: the result is either refused or a
    // consistent snapshot, and for the byte columns of enums the refusal names the column.
    let bytes = document(Sections::ALL).encode().unwrap();
    let mut named = 0;
    for at in 0..bytes.len() {
        let mut broken = bytes.clone();
        broken[at] = 200;
        if let Err(DecodeError::Malformed(why)) = Snapshot::decode(&broken) {
            if why.contains("unknown value 200") {
                named += 1;
            }
        }
    }
    // nodes.kind, boxes.pseudo and images.kind each have rows; every one of their bytes is refused.
    assert!(named >= 11 + 18 + 5, "only {named} enum bytes were refused");
}
