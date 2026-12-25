// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! CSS values as a tree that a program can walk: the "component values" of the CSS Syntax specification
//! (<https://drafts.csswg.org/css-syntax/#component-value>).

use alloc::{string::String, vec::Vec};

use crate::{parse_value, tokenize, Token, TokenKind};

/// A piece of a CSS value: a token, or a function or a block with what is inside it.
#[derive(Clone, Debug, PartialEq)]
pub enum ComponentValue {
    /// A token that opens nothing: an identifier, a number, a comma, white space, and so on.
    Token(Token),
    /// `name(...)`. A `url(...)` without quotes is a [`TokenKind::Url`] token, as in the specification.
    Function { name: String, arguments: Vec<ComponentValue> },
    /// `(...)`, `[...]` or `{...}`; `open` is the opening character.
    Block { open: char, contents: Vec<ComponentValue> },
}

/// How many functions and blocks inside each other become a tree. No real value comes near it, and a tree without a limit
/// would let a text of a million brackets use up the stack of the program that walks or frees it.
pub const MAX_DEPTH: usize = 256;

/// Splits CSS text into component values. Nothing is checked against a property's grammar.
///
/// As the specification says, a function or a block that is not closed ends with the text, and a closing character that
/// closes nothing is a token of its own. Text that nests deeper than [`MAX_DEPTH`] is not taken apart further: what is
/// deeper stands there as plain tokens, its opening and closing characters too.
///
/// ```
/// use cssparse::{parse_component_values, ComponentValue};
/// let values = parse_component_values("calc(1px + (2px * 3))");
/// let ComponentValue::Function { name, arguments } = &values[0] else { panic!() };
/// assert_eq!(name, "calc");
/// assert!(matches!(arguments.last(), Some(ComponentValue::Block { open: '(', .. })));
/// ```
pub fn parse_component_values(css: &str) -> Vec<ComponentValue> {
    // What is open, the innermost last, each with the values read before it.
    let mut open: Vec<(Opened, Vec<ComponentValue>)> = Vec::new();
    // What is open below the greatest depth: what will close it.
    let mut flat: Vec<TokenKind> = Vec::new();
    let mut values = Vec::new();
    for token in tokenize(css) {
        if token.kind != TokenKind::Eof && open.len() == MAX_DEPTH {
            let closer = match token.kind {
                TokenKind::Function | TokenKind::LeftParenthesis => Some(TokenKind::RightParenthesis),
                TokenKind::LeftBracket => Some(TokenKind::RightBracket),
                TokenKind::LeftBrace => Some(TokenKind::RightBrace),
                _ => None,
            };
            if closer.is_some() || !flat.is_empty() {
                if flat.last() == Some(&token.kind) {
                    flat.pop();
                }
                flat.extend(closer);
                values.push(ComponentValue::Token(token));
                continue;
            }
        }
        let opened = match token.kind {
            TokenKind::Eof => break,
            TokenKind::Function => Opened::Function(token.text),
            TokenKind::LeftParenthesis => Opened::Block('('),
            TokenKind::LeftBracket => Opened::Block('['),
            TokenKind::LeftBrace => Opened::Block('{'),
            kind => {
                match open.last() {
                    Some((opened, _)) if opened.closed_by() == kind => close(&mut open, &mut values),
                    _ => values.push(ComponentValue::Token(token)),
                }
                continue;
            }
        };
        open.push((opened, core::mem::take(&mut values)));
    }
    while !open.is_empty() {
        close(&mut open, &mut values);
    }
    values
}

/// Parses `value` as the value of `property`, as [`parse_value`] does, and returns the result as component values: the
/// canonical value, ready to walk. `None` when the property is unknown or the value is not valid for it.
///
/// ```
/// use cssparse::{parse_value_components, ComponentValue, TokenKind};
/// // The value is already in its canonical form: the two lengths are added up.
/// let values = parse_value_components("margin", "calc(1px + 2px) auto").unwrap();
/// let ComponentValue::Function { name, arguments } = &values[0] else { panic!() };
/// assert_eq!((name.as_str(), arguments.len()), ("calc", 1));
/// let ComponentValue::Token(length) = &arguments[0] else { panic!() };
/// assert_eq!((length.number, length.unit.as_deref()), (Some(3.0), Some("px")));
/// assert!(parse_value_components("margin", "red").is_none());
/// ```
pub fn parse_value_components(property: &str, value: &str) -> Option<Vec<ComponentValue>> {
    parse_value(property, value).map(|text| parse_component_values(&text))
}

enum Opened {
    Function(String),
    Block(char),
}

impl Opened {
    fn closed_by(&self) -> TokenKind {
        match self {
            Opened::Block('[') => TokenKind::RightBracket,
            Opened::Block('{') => TokenKind::RightBrace,
            Opened::Function(_) | Opened::Block(_) => TokenKind::RightParenthesis,
        }
    }
}

/// Closes the innermost function or block: `values` are its contents, and become the values of what it is in.
fn close(open: &mut Vec<(Opened, Vec<ComponentValue>)>, values: &mut Vec<ComponentValue>) {
    if let Some((opened, outer)) = open.pop() {
        let contents = core::mem::replace(values, outer);
        values.push(match opened {
            Opened::Function(name) => ComponentValue::Function { name, arguments: contents },
            Opened::Block(open) => ComponentValue::Block { open, contents },
        });
    }
}
