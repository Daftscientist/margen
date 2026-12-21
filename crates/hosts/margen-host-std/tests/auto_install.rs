//! Linking the crate installs it before main: nothing in this test calls install().

#[test]
fn installed_before_main() {
    let host = margen_platform::installed().expect("margen-host-std installs itself when linked");
    assert!(std::ptr::addr_eq(host as *const dyn margen_platform::Platform, &margen_host_std::HOST as *const _));
    assert!(margen_platform::thread::available());
    // Installing it explicitly is then a no-op that succeeds.
    margen_host_std::install().unwrap();
}
