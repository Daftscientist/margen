// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Paints laid-out boxes: turns a tree of boxes with their geometry and style into a flat list of drawing commands,
//! in the order CSS says they are drawn.
//!
//! Layout answers *where* every box is. Painting answers *what is drawn, and on top of what*: backgrounds, borders,
//! text and its decoration lines, floats over the backgrounds of later paragraphs, positioned boxes by `z-index`,
//! content cut off by `overflow`. This crate is that step, and nothing else:
//!
//! - the **input** is a [`BoxTree`] of [`PaintBox`]es: plain data that a program fills from its layout;
//! - the **output** is a `Vec` of [`PaintItem`]s (fill a rectangle, draw a run of text, start a clip...), which any
//!   drawing interface can take: a display list recorder, a rasteriser, a terminal.
//!
//! It is safe Rust on `core` and `alloc` only: no `std`, no dependencies, no engine code, so it runs anywhere and can
//! be tested without a font or a pixel.
//!
//! ```
//! use boxpaint::{paint, BorderSide, BoxTree, Color, Edges, PaintBox, PaintItem, PaintOptions, Rect, TextFragment};
//!
//! let canvas = Rect::new(0.0, 0.0, 300.0, 100.0);
//! let mut tree = BoxTree::new(canvas, PaintBox::block(canvas));
//!
//! // A paragraph with a yellow background and a red border, holding one line of text.
//! let mut paragraph = PaintBox::block(Rect::new(10.0, 10.0, 280.0, 30.0));
//! paragraph.background = Color::rgb(255, 255, 0);
//! paragraph.border = Edges::all(BorderSide::solid(2.0, Color::rgb(255, 0, 0)));
//! let paragraph = tree.append(tree.root(), paragraph);
//! let line = TextFragment { rect: Rect::new(12.0, 12.0, 100.0, 20.0), baseline: 28.0, line: 0 };
//! let text = tree.append(paragraph, PaintBox::text(vec![line], Color::BLACK, 16.0));
//!
//! let items = paint(&tree, &PaintOptions::default());
//! // The background first, then the four sides of the border, then the text on top.
//! assert_eq!(items.len(), 6);
//! assert_eq!(items[0], PaintItem::Rect { rect: Rect::new(10.0, 10.0, 280.0, 30.0), color: Color::rgb(255, 255, 0) });
//! assert!(matches!(items[5], PaintItem::Text { text: id, fragment: 0, .. } if id == text));
//! ```
//!
//! # What it paints
//!
//! Background colours (with `background-clip`), borders in every `border-style`, text runs, underlines, overlines
//! and line-throughs, `visibility`, clipping by `overflow`, and group `opacity`; in the stacking order of CSS 2,
//! Appendix E, with floats, inline-blocks, positioned boxes and `z-index`. The canvas takes the background of the
//! root box, or of the HTML body.
//!
//! Not yet: background images and gradients, rounded corners, shadows, outlines, transforms, filters, list markers,
//! images and form controls. The README lists them.
//!
//! # Text
//!
//! The painter never sees characters or fonts. A text box holds the rectangle and baseline of each run, and a
//! [`PaintItem::Text`] names the run by box and index; the program that built the tree draws it with the font it laid
//! it out with.

#![no_std]
#![forbid(unsafe_code)]

extern crate alloc;

mod border;
mod geometry;
mod item;
mod paint;
mod tree;

pub use geometry::{Color, Edges, Point, Rect};
pub use item::PaintItem;
pub use paint::{paint, PaintOptions};
pub use tree::{BackgroundClip, BorderSide, BorderStyle, BoxId, BoxKind, BoxTree, InlineFragment, PaintBox, Position, TextDecoration, TextFragment};
