//! How long a call across the Rust-C++ boundary takes, for small value functions the engine's layout and paint code
//! calls millions of times. Each function is a few arithmetic instructions in C++, so the time is mostly the call
//! itself: what cross-language LTO (the `release-lto` profile, see docs/DECISIONS.md) can remove by inlining the C++
//! into the Rust. Runs with the tests (`harness = false`) and prints one line per function; it checks the results so
//! the work cannot be optimized away, but sets no time limit.

use std::hint::black_box;
use std::time::Instant;

use gfxtypes::{AffineTransform, LayoutUnit, Point, Rect};

const CALLS: u32 = 4_000_000;

/// Runs `call` CALLS times (after a warm-up) and prints the time per call.
fn measure(name: &str, mut call: impl FnMut(u32) -> f64) {
    let mut sum = 0.0;
    for i in 0..CALLS / 10 {
        sum += call(i);
    }
    let start = Instant::now();
    for i in 0..CALLS {
        sum += call(black_box(i));
    }
    let elapsed = start.elapsed();
    assert!(sum.is_finite(), "{name}: {sum}");
    println!("ffi_bench {name:<28} {:>7.2} ns/call", elapsed.as_secs_f64() * 1e9 / f64::from(CALLS));
}

fn main() {
    let profile = if cfg!(debug_assertions) { "debug" } else { "optimized" };
    println!("ffi_bench: {CALLS} calls per function, {profile} build");
    measure("LayoutUnit::from_f32", |i| f64::from(LayoutUnit::from_f32(black_box(i as f32 * 0.25)).raw()));
    measure("LayoutUnit::round", |i| f64::from(LayoutUnit::from_raw(black_box(i as i32)).round()));
    let a = Rect::new(0.0, 0.0, 100.0, 50.0);
    measure("Rect::intersect", |i| f64::from(black_box(a).intersect(&Rect::new(i as f32 % 80.0, 10.0, 40.0, 40.0)).width));
    measure("Rect::contains", |i| f64::from(u8::from(black_box(a).contains(Point { x: (i % 128) as f32, y: 20.0 }))));
    let t = AffineTransform::new(1.0, 0.5, -0.5, 1.0, 10.0, 20.0);
    measure("AffineTransform::multiply", |i| black_box(t).multiply(&AffineTransform::new(1.0, 0.0, 0.0, 1.0, f64::from(i), 0.0)).e);
    measure("AffineTransform::map_point", |i| f64::from(black_box(t).map_point(Point { x: i as f32, y: 1.0 }).x));
}
