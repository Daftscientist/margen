use htmlparse::{tokenize, Token};

fn start(name: &str) -> impl Fn(&Token) -> bool + '_ {
    move |t| matches!(t, Token::StartTag { name: n, .. } if n == name)
}

#[test]
fn doctype_and_tags() {
    let t = tokenize("<!DOCTYPE html><html><body></body></html>");
    assert!(matches!(&t[0], Token::Doctype { name, force_quirks: false, .. } if name == "html"));
    assert!(t.iter().any(start("html")));
    assert!(t.iter().any(|t| matches!(t, Token::EndTag { name } if name == "body")));
    assert_eq!(t.last(), Some(&Token::Eof));
}

#[test]
fn attributes_and_self_closing() {
    let t = tokenize("<img src=a.png alt='x y' data-k=\"v\"/>");
    match &t[0] {
        Token::StartTag { name, attributes, self_closing } => {
            assert_eq!(name, "img");
            assert!(*self_closing);
            assert_eq!(
                attributes,
                &vec![
                    ("src".to_string(), "a.png".to_string()),
                    ("alt".to_string(), "x y".to_string()),
                    ("data-k".to_string(), "v".to_string())
                ]
            );
        }
        other => panic!("unexpected {other:?}"),
    }
}

#[test]
fn character_references() {
    let t = tokenize("<p>a &amp; b &lt; &#x41; &eacute;</p>");
    assert!(t.iter().any(|t| matches!(t, Token::Characters(s) if s == "a & b < A é")));
}

#[test]
fn comments() {
    let t = tokenize("<!-- hello --><p>");
    assert!(matches!(&t[0], Token::Comment(c) if c == " hello "));
}

fn pi(target: &str, data: &str) -> Token {
    Token::ProcessingInstruction { target: target.into(), data: data.into() }
}

#[test]
fn processing_instruction_has_a_target_and_data() {
    assert_eq!(tokenize("<?something>")[0], pi("something", ""));
    assert_eq!(tokenize("<?something else is good>")[0], pi("something", "else is good"));
    // Leading white space of the data is dropped, and one "?" at its end.
    assert_eq!(tokenize("<?hey   there?>")[0], pi("hey", "there"));
    assert_eq!(tokenize("<?good?>")[0], pi("good", ""));
    // A "?" right after the target is part of the data; only a trailing one is dropped.
    assert_eq!(tokenize("<?hey?there>")[0], pi("hey", "?there"));
    assert_eq!(tokenize("<?hey\nthere=1?>")[0], pi("hey", "there=1"));
    // The data ends at the first ">"; trailing white space stays.
    let t = tokenize("<?t d > ?>");
    assert_eq!(t[0], pi("t", "d "));
    assert_eq!(t[1], Token::Characters(" ?>".into()));
    // The target may use letters, digits, "-" and "_" after its first letter or "_".
    assert_eq!(tokenize("<?_a-B_9 x>")[0], pi("_a-B_9", "x"));
}

#[test]
fn processing_instruction_lookalikes_are_comments() {
    // A character that cannot be in a target, or a target that cannot start with its first character.
    for (html, text) in [
        ("<?a$>", "?a$"),
        ("<?namespace:tag>", "?namespace:tag"),
        ("<?a<b>", "?a<b"),
        ("<?\u{1F680}-launch>", "?\u{1F680}-launch"),
        ("<?1st-place>", "?1st-place"),
        ("<?-x>", "?-x"),
        ("<? >", "? "),
    ] {
        assert_eq!(tokenize(html)[0], Token::Comment(text.into()), "{html}");
    }
    // A target starting with "xml" in any letter case is reserved for XML.
    for (html, text) in [("<?xml>", "?xml"), ("<?XML-stylesheet>", "?XML-stylesheet"), ("<?xMl a=b?>", "?xMl a=b?")] {
        assert_eq!(tokenize(html)[0], Token::Comment(text.into()), "{html}");
    }
    // "xm" alone is an ordinary target.
    assert_eq!(tokenize("<?xm>")[0], pi("xm", ""));
}

#[test]
fn processing_instruction_cut_off_by_the_end_of_input_is_dropped() {
    for html in ["<?", "<?start", "<?start?", "<?start data", "<?start ? ?"] {
        assert_eq!(tokenize(html), vec![Token::Eof], "{html}");
    }
    // Only a "<?" followed by white space is still a comment when the input ends.
    assert_eq!(tokenize("<? "), vec![Token::Comment("? ".into()), Token::Eof]);
}

#[test]
fn input_cut_off_inside_a_comment_still_gives_the_comment() {
    // The end of the input reaches the tokenizer as an end-of-file character, which finishes the comment.
    assert_eq!(tokenize("<!-- cut"), vec![Token::Comment(" cut".into()), Token::Eof]);
    assert_eq!(tokenize("<!x "), vec![Token::Comment("x ".into()), Token::Eof]);
}

#[test]
fn processing_instruction_is_text_inside_raw_text_elements() {
    for html in ["<script><?x></script>", "<style><?x></style>", "<textarea><?x></textarea>", "<title><?x></title>"] {
        let t = tokenize(html);
        assert!(t.iter().any(|t| matches!(t, Token::Characters(s) if s == "<?x>")), "{html}");
        assert!(!t.iter().any(|t| matches!(t, Token::ProcessingInstruction { .. })), "{html}");
    }
}

#[test]
fn script_and_style_are_raw_text() {
    let t = tokenize("<script>if (a<b && c>d) { x = '<p>'; }</script><style>a > b { }</style>");
    assert!(t.iter().any(|t| matches!(t, Token::Characters(s) if s == "if (a<b && c>d) { x = '<p>'; }")));
    assert!(t.iter().any(|t| matches!(t, Token::Characters(s) if s == "a > b { }")));
    // nothing inside them became a tag
    assert_eq!(t.iter().filter(|t| matches!(t, Token::StartTag { .. })).count(), 2);
}

#[test]
fn title_is_rcdata() {
    let t = tokenize("<title>a &amp; <b></title>");
    assert!(t.iter().any(|t| matches!(t, Token::Characters(s) if s == "a & <b>")));
}

#[test]
fn empty_input() {
    assert_eq!(tokenize(""), vec![Token::Eof]);
}
