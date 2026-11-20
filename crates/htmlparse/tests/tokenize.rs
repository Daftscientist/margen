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
