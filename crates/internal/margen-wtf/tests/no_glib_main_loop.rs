//! The run loop does not use GLib's main loop: a binary that drives it has no `g_main_loop_*`,
//! `g_main_context_*` or `g_source_*` symbol, defined or referenced.

use std::process::Command;
use std::time::{Duration, Instant};

use margen_wtf::{HostLoop, Timer};

#[test]
fn the_run_loop_links_no_glib_main_loop() {
    // Use every part of the run loop, so that its code is linked into this test binary.
    let host = HostLoop::attach().expect("this test's thread is WebKit's main thread");
    host.set_waker(|| {});
    host.set_clock(Instant::now);
    let timer = Timer::new(&host, || {});
    timer.set_priority(1);
    timer.start_one_shot(Duration::from_millis(1));
    host.dispatcher().dispatch(|| {});
    assert_eq!(host.run_pending(Instant::now() + Duration::from_secs(1)), None);

    let binary = std::env::current_exe().expect("the test binary's path");
    let output = Command::new("nm")
        .arg(&binary)
        .output()
        .expect("running nm (from binutils, which the build environment installs)");
    assert!(output.status.success(), "nm failed: {}", String::from_utf8_lossy(&output.stderr));
    let symbols = String::from_utf8_lossy(&output.stdout);
    // Mach-O puts an underscore before every C symbol.
    let prefix = if cfg!(target_os = "macos") { "_" } else { "" };
    let names: Vec<&str> =
        symbols.lines().filter_map(|line| line.split_whitespace().last()).map(|name| name.strip_prefix(prefix).unwrap_or(name)).collect();

    // The binary really contains the run loop (so the check below means something).
    assert!(names.contains(&"margen_run_pending_work"), "the run loop is linked into {}", binary.display());
    assert!(names.iter().any(|name| name.contains("RunLoop") && name.contains("runPendingWork")));

    let glib_main_loop: Vec<&str> = names
        .iter()
        .copied()
        .filter(|name| ["g_main_loop", "g_main_context", "g_source"].iter().any(|prefix| name.starts_with(prefix)))
        .collect();
    assert!(glib_main_loop.is_empty(), "GLib main loop symbols linked: {glib_main_loop:?}");
}
