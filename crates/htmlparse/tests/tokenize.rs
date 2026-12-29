use htmlparse::{tokenize, tokenize_spanned, Token};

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

/// The source text of every token.
fn sources(html: &str) -> Vec<&str> {
    let tokens = tokenize_spanned(html);
    // The spans cover the whole input in order.
    let mut end = 0;
    for token in &tokens {
        assert_eq!(token.span.start, end, "{html}");
        end = token.span.end;
    }
    assert_eq!(end, html.len(), "{html}");
    tokens.iter().map(|token| &html[token.span.clone()]).collect()
}

#[test]
fn every_token_has_its_place_in_the_input() {
    assert_eq!(sources("<!doctype html><p class='a>b'>Hi</p><!-- c -->"), ["<!doctype html>", "<p class='a>b'>", "Hi", "</p>", "<!-- c -->", ""]);
    // Character references count as written, also when the decoded text is shorter or longer.
    assert_eq!(sources("a &amp; b&lt;<br>&notin;"), ["a &amp; b&lt;", "<br>", "&notin;", ""]);
    // Line ends count as written; the tokenizer turns both into one line feed.
    assert_eq!(sources("a\r\nb\r<i>\r\n</i>"), ["a\r\nb\r", "<i>", "\r\n", "</i>", ""]);
    // Offsets are bytes of UTF-8, whatever the characters are.
    assert_eq!(sources("é€😀<b>😀</b>é"), ["é€😀", "<b>", "😀", "</b>", "é", ""]);
    assert_eq!(sources("<?go now?>x"), ["<?go now?>", "x", ""]);
    assert_eq!(sources(""), [""]);
}

#[test]
fn raw_text_ends_where_its_end_tag_starts() {
    assert_eq!(sources("<script>a</b></script >x"), ["<script>", "a</b>", "</script >", "x", ""]);
    assert_eq!(sources("<title>a &amp; </titles></TITLE>"), ["<title>", "a &amp; </titles>", "</TITLE>", ""]);
    assert_eq!(sources("<style></style>"), ["<style>", "</style>", ""]);
    assert_eq!(sources("<textarea>é</textarea/><p>"), ["<textarea>", "é", "</textarea/>", "<p>", ""]);
    // No end tag: everything is text.
    assert_eq!(sources("<script>a</scrip>"), ["<script>", "a</scrip>", ""]);
}

#[test]
fn raw_text_ends_where_its_cut_off_end_tag_starts() {
    // The end tag gives no token, so it belongs to the end of the input.
    assert_eq!(tokenize("<script>a</script ")[1..], [Token::Characters("a".into()), Token::Eof]);
    assert_eq!(sources("<script>a</script "), ["<script>", "a", "</script "]);
    assert_eq!(sources("<script>a</script x='</b>"), ["<script>", "a", "</script x='</b>"]);
    assert_eq!(sources("<style>é</STYLE/"), ["<style>", "é", "</STYLE/"]);
    assert_eq!(sources("<style>a</style\r\n"), ["<style>", "a", "</style\r\n"]);
    assert_eq!(sources("<title>&lt;/b></title\n"), ["<title>", "&lt;/b>", "</title\n"]);
    assert_eq!(sources("<script></script "), ["<script>", "</script "]);
    // Without a character after the name it is not known to be the end tag, and is text.
    assert_eq!(sources("<script>a</script"), ["<script>", "a</script", ""]);
    assert_eq!(sources("<script>a</scripts "), ["<script>", "a</scripts ", ""]);
    // The end tag of a script inside "<!--" is text of the outer script; the one after it is not.
    assert_eq!(sources("<script><!--<script></script "), ["<script>", "<!--<script></script ", ""]);
    assert_eq!(sources("<script><!--<script></script </script "), ["<script>", "<!--<script></script ", "</script "]);
}

#[test]
fn markup_without_a_token_belongs_to_the_next_one() {
    assert_eq!(sources("a</>b"), ["a</>b", ""]);
    assert_eq!(sources("<i></><b>"), ["<i>", "</><b>", ""]);
    // A tag that the input cuts off gives no token.
    assert_eq!(sources("<i><b class="), ["<i>", "<b class="]);
}
