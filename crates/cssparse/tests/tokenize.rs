use cssparse::{tokenize, TokenKind::*};

fn kinds(css: &str) -> Vec<cssparse::TokenKind> {
    tokenize(css).into_iter().map(|t| t.kind).collect()
}

#[test]
fn rule_with_declaration() {
    assert_eq!(
        kinds("a{color:red}"),
        vec![Ident, LeftBrace, Ident, Colon, Ident, RightBrace, Eof]
    );
}

#[test]
fn dimension_percentage_number() {
    let t = tokenize("10px 50% 1.5 -3");
    let numeric: Vec<_> = t.iter().filter(|t| matches!(t.kind, Dimension | Percentage | Number)).collect();
    assert_eq!(numeric.len(), 4);
    assert_eq!(numeric[0].kind, Dimension);
    assert_eq!(numeric[0].number, Some(10.0));
    assert_eq!(numeric[0].unit.as_deref(), Some("px"));
    assert!(numeric[0].is_integer);
    assert_eq!(numeric[1].kind, Percentage);
    assert_eq!(numeric[2].number, Some(1.5));
    assert!(!numeric[2].is_integer);
    assert_eq!(numeric[3].number, Some(-3.0));
}

#[test]
fn hash_at_keyword_string_url_function() {
    let t = tokenize("#id @media \"s\" url(x.png) calc(1px)");
    let find = |k| t.iter().find(|t| t.kind == k).unwrap();
    assert_eq!(find(Hash).text, "id");
    assert!(find(Hash).hash_is_id);
    assert_eq!(find(AtKeyword).text, "media");
    assert_eq!(find(String).text, "s");
    assert_eq!(find(Url).text, "x.png");
    assert_eq!(find(Function).text, "calc");
}

#[test]
fn delimiters_and_unicode() {
    let t = tokenize("> + é");
    assert!(t.iter().any(|t| t.delimiter == Some('>')));
    assert!(t.iter().any(|t| t.kind == Ident && t.text == "é"));
}

#[test]
fn empty_input_is_just_eof() {
    assert_eq!(kinds(""), vec![Eof]);
}
