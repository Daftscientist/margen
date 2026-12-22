// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The engine side: a document's HostResourceRequester asked for style sheets, @import sheets, fonts and images as
//! WebKit's code asks, with CORS, Content-Security-Policy, redirects and data: URLs, through a hook serving a fake site.
//! The checks are C++ (tests/fixture/engine_fixture.cpp); each test runs one group on the engine thread.
#![cfg(feature = "engine")]

// Linked for their code: the requester's library is this crate's, and CachedFont's code is cssstyle's.
use cssstyle as _;
use loader as _;

#[link(name = "margen_loader_engine_fixture", kind = "static")]
extern "C" {
    fn margen_loader_engine_test_style_sheets() -> std::ffi::c_int;
    fn margen_loader_engine_test_fonts_and_cors() -> std::ffi::c_int;
    fn margen_loader_engine_test_images_and_data_urls() -> std::ffi::c_int;
    fn margen_loader_engine_test_content_security_policy() -> std::ffi::c_int;
    fn margen_loader_engine_test_redirects() -> std::ffi::c_int;
    fn margen_loader_engine_test_without_hook() -> std::ffi::c_int;
    fn margen_loader_engine_test_controls_in_a_page() -> std::ffi::c_int;
    fn margen_loader_engine_test_record_then_replay() -> std::ffi::c_int;
}

fn run(test: unsafe extern "C" fn() -> std::ffi::c_int) {
    let failures = cssstyle::STYLE_LAYER.run(move || unsafe { test() });
    assert_eq!(failures, 0, "{failures} check(s) failed; see stderr");
}

#[test]
fn style_sheets_and_imports_load_through_the_hook() {
    run(margen_loader_engine_test_style_sheets);
}

#[test]
fn a_cross_origin_font_without_cors_headers_is_refused() {
    run(margen_loader_engine_test_fonts_and_cors);
}

#[test]
fn images_load_and_data_urls_need_no_hook() {
    run(margen_loader_engine_test_images_and_data_urls);
}

#[test]
fn content_security_policy_refuses_before_the_hook_is_asked() {
    run(margen_loader_engine_test_content_security_policy);
}

#[test]
fn redirects_are_followed_and_checked() {
    run(margen_loader_engine_test_redirects);
}

#[test]
fn without_a_hook_only_data_urls_load() {
    run(margen_loader_engine_test_without_hook);
}

#[test]
fn controls_refuse_private_addresses_apply_rules_and_limits_to_a_page() {
    run(margen_loader_engine_test_controls_in_a_page);
}

#[test]
fn a_page_recorded_then_replayed_gets_the_same_answers() {
    run(margen_loader_engine_test_record_then_replay);
}
