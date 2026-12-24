//! The Markdown renderer the site uses: the subset the reference and the guides are written in.

use margen_docgen::markdown::{escape, render, slug};

#[test]
fn headings_get_anchors() {
    let r = render("# Title\n\n## getAttribute\n\n## Errors and status codes {#status}\n");
    let ids: Vec<&str> = r.headings.iter().map(|h| h.id.as_str()).collect();
    assert_eq!(ids, ["title", "getattribute", "status"]);
    assert!(r.html.contains("id=\"status\""), "{}", r.html);
    assert_eq!(slug("Styles and layout"), "styles-and-layout");
}

#[test]
fn a_heading_is_a_link_to_itself() {
    let r = render("# Title\n\n## Use `a`\n\n## See [b](b.md)\n");
    assert!(r.html.contains("<h1 id=\"title\">Title</h1>"), "{}", r.html);
    assert!(r.html.contains("<h2 id=\"use-a\"><a href=\"#use-a\">Use <code>a</code></a></h2>"), "{}", r.html);
    // Not a link in a link.
    assert!(r.html.contains("<h2 id=\"see-b\">See <a href=\"b.html\">b</a></h2>"), "{}", r.html);
}

#[test]
fn names_in_tables_break_between_their_words() {
    let names = render("| A | B |\n|---|---|\n| `getAttribute` | `get_attribute` `x` |\n").html;
    assert!(names.contains("<div class=\"table names\">") && names.contains("<code>getAttribute</code>") && names.contains("<code>get_<wbr>attribute</code>"), "{names}");
    assert!(render("| A |\n|---|\n| words |\n").html.contains("<div class=\"table\">"));
}

#[test]
fn code_is_escaped_and_highlighted() {
    let r = render("```c\nif (a < b) margen_string_free(&s);\n```\n");
    assert!(r.html.contains("&lt;"), "{}", r.html);
    assert!(!r.html.contains("a < b"));
    assert!(r.html.contains("<pre"));
    assert_eq!(escape("<a href=\"x\">&</a>"), "&lt;a href=&quot;x&quot;&gt;&amp;&lt;/a&gt;");
}

#[test]
fn tables_lists_links_and_inline_code() {
    let r = render("| A | B |\n|---|---|\n| `x` | [spec](https://dom.spec.whatwg.org/) |\n\n- one\n- **two**\n");
    assert!(r.html.contains("<table>") && r.html.contains("<code>x</code>"), "{}", r.html);
    assert!(r.html.contains("<a href=\"https://dom.spec.whatwg.org/\" rel=\"noopener\">spec</a>"), "{}", r.html);
    assert!(r.html.contains("<li>one</li>") && r.html.contains("<strong>two</strong>"), "{}", r.html);
}

#[test]
fn links_to_markdown_pages_become_html_pages() {
    // Pages link each other as .md, so the Markdown copies work on their own; the HTML links the HTML.
    let r = render("See [Element](../reference/Element.md#getAttribute).\n");
    assert!(r.html.contains("href=\"../reference/Element.html#getAttribute\""), "{}", r.html);
}

#[test]
fn raw_html_in_text_is_not_trusted() {
    let r = render("A <script>alert(1)</script> in text.\n");
    assert!(!r.html.contains("<script>"), "{}", r.html);
}
