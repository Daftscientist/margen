// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The command line of the example: `html-to-png page.html page.png`.

use html_to_png::Options;
use std::path::PathBuf;
use std::process::ExitCode;

const USAGE: &str = "\
usage: html-to-png [options] <page.html> <picture.png>

Renders the HTML file to a PNG picture of the viewport.

options:
  --width <pixels>    viewport width in CSS pixels (default 800)
  --height <pixels>   viewport height in CSS pixels (default 600)
  --scale <number>    device pixels per CSS pixel (default 1)
  --fonts <directory> draw text with the font files in this directory instead of the bundled fonts
  --transparent       leave the pixels the page does not paint transparent (default: white)";

struct Arguments {
    options: Options,
    fonts: Option<PathBuf>,
    page: PathBuf,
    picture: PathBuf,
}

fn arguments() -> Result<Arguments, String> {
    let mut options = Options::default();
    let mut fonts = None;
    let mut files = Vec::new();
    let mut arguments = std::env::args().skip(1);
    while let Some(argument) = arguments.next() {
        let mut value = |name: &str| arguments.next().ok_or(format!("{name} needs a value"));
        match argument.as_str() {
            "--width" => options.width = value("--width")?.parse().map_err(|_| "--width takes a whole number of pixels")?,
            "--height" => options.height = value("--height")?.parse().map_err(|_| "--height takes a whole number of pixels")?,
            "--scale" => options.scale = value("--scale")?.parse().map_err(|_| "--scale takes a number")?,
            "--fonts" => fonts = Some(PathBuf::from(value("--fonts")?)),
            "--transparent" => options.background = None,
            option if option.starts_with("--") => return Err(format!("unknown option {option}")),
            _ => files.push(PathBuf::from(argument)),
        }
    }
    let [page, picture] = <[PathBuf; 2]>::try_from(files).map_err(|_| "give the HTML file and the PNG file to write".to_string())?;
    Ok(Arguments { options, fonts, page, picture })
}

fn run(arguments: &Arguments) -> Result<(), String> {
    let fonts = match &arguments.fonts {
        Some(directory) => Some(html_to_png::fonts_from(directory).map_err(|error| format!("{}: {error}", directory.display()))?),
        None => None,
    };
    let html = std::fs::read_to_string(&arguments.page).map_err(|error| format!("{}: {error}", arguments.page.display()))?;
    let render = || html_to_png::render(&html, &arguments.options);
    let picture = match &fonts {
        Some(fonts) => fonts.run(render),
        None => render(),
    }
    .map_err(|error| error.to_string())?;
    for note in &picture.not_painted {
        eprintln!("html-to-png: not painted yet: {note}");
    }
    std::fs::write(&arguments.picture, picture.to_png()).map_err(|error| format!("{}: {error}", arguments.picture.display()))?;
    Ok(())
}

fn main() -> ExitCode {
    let arguments = match arguments() {
        Ok(arguments) => arguments,
        Err(message) => {
            eprintln!("html-to-png: {message}\n\n{USAGE}");
            return ExitCode::from(2);
        }
    };
    match run(&arguments) {
        Ok(()) => ExitCode::SUCCESS,
        Err(message) => {
            eprintln!("html-to-png: {message}");
            ExitCode::FAILURE
        }
    }
}
