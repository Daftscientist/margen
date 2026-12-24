// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let phone = Window::new(WindowInit {
        html: Some("<h1>Hello</h1>".into()),
        width: 390,
        height: 844,
        device_pixel_ratio: 3.0,
        color_scheme: Some("dark".into()),
        ..Default::default()
    })?;
    println!("{} {} {}", phone.inner_width(), phone.inner_height(), phone.device_pixel_ratio());

    let wrong = Window::new(WindowInit { color_scheme: Some("sepia".into()), ..Default::default() });
    println!("{}", wrong.err().unwrap().name);
    Ok(())
}
