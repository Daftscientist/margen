// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{Window, WindowInit};

fn main() {
    let window = Window::new(WindowInit::default()).unwrap();
    let document = window.document();

    match document.query_selector("!!") {
        Ok(_) => unreachable!(),
        Err(error) => println!("{} {}", error.name, error.code),
    }

    match document.query_selector("h1") {
        Ok(None) => println!("no match, no error"),
        Ok(Some(_)) | Err(_) => unreachable!(),
    }
}
