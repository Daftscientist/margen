//! The HTML tokenizer (`htmlparse`): every input must tokenize to a token list that ends in an end-of-file token.
#![no_main]

use libfuzzer_sys::fuzz_target;

fuzz_target!(|data: &[u8]| {
    let html = margen_fuzz::text(data);
    let tokens = htmlparse::tokenize(&html);
    assert!(matches!(tokens.last(), Some(htmlparse::Token::Eof)), "the token list must end with Eof");
});
