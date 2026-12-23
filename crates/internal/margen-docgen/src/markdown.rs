//! A small Markdown renderer for the pages this crate writes and the guides we write by hand.
//!
//! It covers what those use and nothing more: headings (with `{#id}` anchors), paragraphs, emphasis, code spans, links,
//! fenced code (highlighted by [`crate::highlight`]), bullet and numbered lists (nested by indentation), tables,
//! block quotes, rules and hard line breaks. Links to `.md` files are rewritten to `.html`, so the Markdown pages and
//! the HTML pages link to their own kind.

use crate::highlight;

/// A heading of the rendered page, for its table of contents.
#[derive(Clone, Debug, PartialEq)]
pub struct Heading {
    pub level: u8,
    pub id: String,
    /// Plain text.
    pub text: String,
}

pub struct Rendered {
    pub html: String,
    pub headings: Vec<Heading>,
}

pub fn escape(s: &str) -> String {
    let mut o = String::with_capacity(s.len());
    for c in s.chars() {
        match c {
            '&' => o.push_str("&amp;"),
            '<' => o.push_str("&lt;"),
            '>' => o.push_str("&gt;"),
            '"' => o.push_str("&quot;"),
            c => o.push(c),
        }
    }
    o
}

/// A heading's id from its text: lower case, words joined with `-`.
pub fn slug(text: &str) -> String {
    let mut s = String::new();
    let mut dash = false;
    for c in text.chars() {
        if c.is_alphanumeric() {
            if dash && !s.is_empty() {
                s.push('-');
            }
            dash = false;
            s.extend(c.to_lowercase());
        } else {
            dash = true;
        }
    }
    s
}

/// A heading whose text is its own link, so that its address is easy to copy. `html` is the text as HTML; a heading that
/// already holds a link stays as it is.
pub fn heading(level: usize, id: &str, html: &str) -> String {
    let id = escape(id);
    let text = if level > 1 && !html.contains("<a ") { format!("<a href=\"#{id}\">{html}</a>") } else { html.to_string() };
    format!("<h{level} id=\"{id}\">{text}</h{level}>")
}

/// A name, already as HTML, that may break after `_` or before a capital letter, so that long names fit a phone.
pub fn breakable(html: &str) -> String {
    let mut out = String::new();
    let mut previous = ' ';
    for c in html.chars() {
        if c.is_ascii_uppercase() && previous.is_ascii_lowercase() {
            out.push_str("<wbr>");
        }
        out.push(c);
        if c == '_' {
            out.push_str("<wbr>");
        }
        previous = c;
    }
    out
}

/// A name in running text: a short one moves to the next line as a whole, a long one breaks where its words do.
pub fn long_name(html: &str) -> String {
    if html.len() > 24 { breakable(html) } else { html.to_string() }
}

/// The cell of a table. Columns are narrow on a phone, so the names in it may break where their words do.
fn cell(tag: &str, text: &str) -> String {
    let mut parts = inline(text).replace("<wbr>", "");
    let mut out = String::new();
    while let Some((before, rest)) = parts.split_once("<code>") {
        let (code, after) = rest.split_once("</code>").unwrap_or((rest, ""));
        out.push_str(&format!("{before}<code>{}</code>", breakable(code)));
        parts = after.to_string();
    }
    format!("<{tag}>{out}{parts}</{tag}>")
}

/// Whether a cell holds nothing but names in code spans, which may be links.
fn only_code(cell: &str) -> bool {
    let words: String = cell.split("](").enumerate().map(|(n, part)| if n == 0 { part } else { part.split_once(')').map_or("", |(_, rest)| rest) }).collect();
    let cell = words.replace('[', "");
    cell.starts_with('`') && cell.split('`').step_by(2).all(|between| between.trim().is_empty())
}

/// `.md` links to `.html`, keeping the fragment; other links unchanged.
fn rewrite_link(url: &str) -> String {
    if url.contains("://") || url.starts_with('#') || url.starts_with("mailto:") {
        return url.to_string();
    }
    let (path, frag) = match url.split_once('#') {
        Some((p, f)) => (p, Some(f)),
        None => (url, None),
    };
    let path = match path.strip_suffix(".md") {
        Some(p) => format!("{p}.html"),
        None => path.to_string(),
    };
    match frag {
        Some(f) => format!("{path}#{f}"),
        None => path,
    }
}

/// Inline Markdown to HTML.
pub fn inline(s: &str) -> String {
    let chars: Vec<char> = s.chars().collect();
    let mut o = String::new();
    let mut i = 0;
    while i < chars.len() {
        let c = chars[i];
        match c {
            '\\' if i + 1 < chars.len() && "\\`*_[]()#|<>!-".contains(chars[i + 1]) => {
                o.push_str(&escape(&chars[i + 1].to_string()));
                i += 2;
            }
            '`' => {
                let mut n = 0;
                while i + n < chars.len() && chars[i + n] == '`' {
                    n += 1;
                }
                let fence: String = "`".repeat(n);
                let rest: String = chars[i + n..].iter().collect();
                match rest.find(&fence) {
                    Some(end) => {
                        let code = &rest[..end];
                        let code = if code.starts_with(' ') && code.ends_with(' ') && code.len() > 1 { &code[1..code.len() - 1] } else { code };
                        o.push_str(&format!("<code>{}</code>", code.split(' ').map(|w| long_name(&escape(w))).collect::<Vec<_>>().join(" ")));
                        i += n + rest[..end].chars().count() + n;
                    }
                    None => {
                        o.push_str(&fence);
                        i += n;
                    }
                }
            }
            '*' | '_' if c == '*' || (i == 0 || !chars[i - 1].is_alphanumeric()) => {
                let double = i + 1 < chars.len() && chars[i + 1] == c;
                let marker: String = if double { format!("{c}{c}") } else { c.to_string() };
                let rest: String = chars[i + marker.len()..].iter().collect();
                let close = find_closing(&rest, &marker);
                match close {
                    Some(end) if end > 0 && !rest.starts_with(' ') => {
                        let inner = inline(&rest[..end]);
                        if double {
                            o.push_str(&format!("<strong>{inner}</strong>"));
                        } else {
                            o.push_str(&format!("<em>{inner}</em>"));
                        }
                        i += marker.len() + rest[..end].chars().count() + marker.len();
                    }
                    _ => {
                        o.push(c);
                        i += 1;
                    }
                }
            }
            '[' => {
                let rest: String = chars[i + 1..].iter().collect();
                if let Some((text, url, used)) = parse_link(&rest) {
                    let href = rewrite_link(&url);
                    let ext = if url.contains("://") { " rel=\"noopener\"" } else { "" };
                    o.push_str(&format!("<a href=\"{}\"{ext}>{}</a>", escape(&href), inline(&text)));
                    i += 1 + used;
                } else {
                    o.push('[');
                    i += 1;
                }
            }
            '<' => {
                // Inline HTML is not used by the sources; escape everything.
                o.push_str("&lt;");
                i += 1;
            }
            '>' => {
                o.push_str("&gt;");
                i += 1;
            }
            '&' => {
                o.push_str("&amp;");
                i += 1;
            }
            '"' => {
                o.push_str("&quot;");
                i += 1;
            }
            c => {
                o.push(c);
                i += 1;
            }
        }
    }
    o
}

/// The byte offset of the closing emphasis marker in `s`, skipping code spans.
fn find_closing(s: &str, marker: &str) -> Option<usize> {
    let mut in_code = false;
    let bytes = s.as_bytes();
    let mut i = 0;
    while i < s.len() {
        if bytes[i] == b'`' {
            in_code = !in_code;
        } else if !in_code && s[i..].starts_with(marker) && i > 0 && bytes[i - 1] != b' ' {
            // `**` must not be read as the end of a single `*`.
            if marker.len() == 1 && s[i..].starts_with(&marker.repeat(2)) {
                i += 2;
                continue;
            }
            return Some(i);
        }
        i += 1;
    }
    None
}

/// `text](url)` after a `[`: (text, url, characters used).
fn parse_link(s: &str) -> Option<(String, String, usize)> {
    let mut depth = 0;
    let mut in_code = false;
    let mut end_text = None;
    for (i, c) in s.char_indices() {
        match c {
            '`' => in_code = !in_code,
            '[' if !in_code => depth += 1,
            ']' if !in_code => {
                if depth == 0 {
                    end_text = Some(i);
                    break;
                }
                depth -= 1;
            }
            _ => {}
        }
    }
    let et = end_text?;
    let after = &s[et + 1..];
    let url_part = after.strip_prefix('(')?;
    let close = url_part.find(')')?;
    let url = url_part[..close].trim().to_string();
    if url.contains(' ') {
        return None;
    }
    let used = s[..et].chars().count() + 1 + 1 + url_part[..close].chars().count() + 1;
    Some((s[..et].to_string(), url, used))
}

/// Plain text of inline Markdown (for headings in the table of contents and for search).
pub fn plain(s: &str) -> String {
    let mut o = String::new();
    let mut chars = s.chars().peekable();
    while let Some(c) = chars.next() {
        match c {
            '`' | '*' => {}
            '[' => {}
            ']' => {
                if chars.peek() == Some(&'(') {
                    for d in chars.by_ref() {
                        if d == ')' {
                            break;
                        }
                    }
                }
            }
            c => o.push(c),
        }
    }
    o.trim().to_string()
}

fn split_row(l: &str) -> Vec<String> {
    let t = l.trim();
    let t = t.strip_prefix('|').unwrap_or(t);
    let t = t.strip_suffix('|').unwrap_or(t);
    let mut cells = Vec::new();
    let mut cur = String::new();
    let mut in_code = false;
    let mut prev = ' ';
    for c in t.chars() {
        if c == '`' {
            in_code = !in_code;
        }
        if c == '|' && !in_code && prev != '\\' {
            cells.push(cur.trim().to_string());
            cur.clear();
        } else {
            if c == '|' && prev == '\\' {
                cur.pop();
            }
            cur.push(c);
        }
        prev = c;
    }
    cells.push(cur.trim().to_string());
    cells
}

fn is_table_sep(l: &str) -> bool {
    let t = l.trim();
    t.starts_with('|') && t.chars().all(|c| matches!(c, '|' | '-' | ':' | ' '))
}

fn list_marker(l: &str) -> Option<(usize, bool, &str)> {
    let indent = l.len() - l.trim_start().len();
    let t = l.trim_start();
    if let Some(rest) = t.strip_prefix("- ") {
        return Some((indent, false, rest));
    }
    let digits = t.chars().take_while(|c| c.is_ascii_digit()).count();
    if digits > 0 && t[digits..].starts_with(". ") {
        return Some((indent, true, &t[digits + 2..]));
    }
    None
}

/// Renders a list starting at `lines[*i]`, at the indentation of that line.
fn render_list(lines: &[&str], i: &mut usize, o: &mut String) {
    let Some((indent, ordered, _)) = list_marker(lines[*i]) else { return };
    o.push_str(if ordered { "<ol>\n" } else { "<ul>\n" });
    while *i < lines.len() {
        let Some((ind, ord, text)) = list_marker(lines[*i]) else { break };
        if ind < indent || ord != ordered && ind == indent {
            break;
        }
        if ind > indent {
            render_list(lines, i, o);
            continue;
        }
        let mut item = text.to_string();
        *i += 1;
        // Continuation lines of the item.
        while *i < lines.len() && !lines[*i].trim().is_empty() && list_marker(lines[*i]).is_none() && lines[*i].starts_with(' ') {
            item.push(' ');
            item.push_str(lines[*i].trim());
            *i += 1;
        }
        o.push_str(&format!("<li>{}", inline(&item)));
        if *i < lines.len() {
            if let Some((ind2, _, _)) = list_marker(lines[*i]) {
                if ind2 > indent {
                    o.push('\n');
                    render_list(lines, i, o);
                }
            }
        }
        o.push_str("</li>\n");
        // A blank line between items keeps the list going.
        if *i + 1 < lines.len() && lines[*i].trim().is_empty() && list_marker(lines[*i + 1]).is_some_and(|(n, _, _)| n == indent) {
            *i += 1;
        }
    }
    o.push_str(if ordered { "</ol>\n" } else { "</ul>\n" });
}

/// Renders a Markdown document.
pub fn render(md: &str) -> Rendered {
    let lines: Vec<&str> = md.lines().collect();
    let mut o = String::new();
    let mut headings = Vec::new();
    let mut used_ids: Vec<String> = Vec::new();
    let mut i = 0;
    while i < lines.len() {
        let l = lines[i];
        let t = l.trim();
        if t.is_empty() {
            i += 1;
            continue;
        }
        if let Some(info) = t.strip_prefix("```") {
            let lang = info.split_whitespace().next().unwrap_or("").to_string();
            let mut code = Vec::new();
            i += 1;
            while i < lines.len() && !lines[i].trim_start().starts_with("```") {
                code.push(lines[i]);
                i += 1;
            }
            i += 1;
            let code = code.join("\n");
            let label = if lang.is_empty() { String::new() } else { format!(" data-lang=\"{}\"", escape(&lang)) };
            o.push_str(&format!("<div class=\"code\"{label}><button class=\"copy\" type=\"button\">Copy</button><pre tabindex=\"0\"><code class=\"language-{}\">{}</code></pre></div>\n", escape(&lang), highlight::highlight(&lang, &code)));
            continue;
        }
        if t.starts_with('#') {
            let level = t.chars().take_while(|c| *c == '#').count();
            if (1..=6).contains(&level) && t[level..].starts_with(' ') {
                let mut text = t[level..].trim().to_string();
                let mut id = None;
                if let Some(open) = text.rfind(" {#") {
                    if text.ends_with('}') {
                        id = Some(text[open + 3..text.len() - 1].to_string());
                        text.truncate(open);
                    }
                }
                let mut id = id.unwrap_or_else(|| slug(&plain(&text)));
                if used_ids.contains(&id) {
                    let mut n = 2;
                    while used_ids.contains(&format!("{id}-{n}")) {
                        n += 1;
                    }
                    id = format!("{id}-{n}");
                }
                used_ids.push(id.clone());
                headings.push(Heading { level: level as u8, id: id.clone(), text: plain(&text) });
                o.push_str(&heading(level, &id, &inline(&text)));
                o.push('\n');
                i += 1;
                continue;
            }
        }
        if t == "---" {
            o.push_str("<hr>\n");
            i += 1;
            continue;
        }
        if t.starts_with('|') && i + 1 < lines.len() && is_table_sep(lines[i + 1]) {
            let head = split_row(t);
            // A table of names shows each on a line of its own.
            let names = lines[i + 2..].iter().take_while(|l| l.trim().starts_with('|')).all(|l| split_row(l).iter().all(|c| only_code(c)));
            o.push_str(if names { "<div class=\"table names\"><table>\n<thead><tr>" } else { "<div class=\"table\"><table>\n<thead><tr>" });
            for h in &head {
                o.push_str(&cell("th", h));
            }
            o.push_str("</tr></thead>\n<tbody>\n");
            i += 2;
            while i < lines.len() && lines[i].trim().starts_with('|') {
                o.push_str("<tr>");
                for (n, c) in split_row(lines[i]).iter().enumerate() {
                    // The first column says what a row is about, so its name stays whole.
                    o.push_str(&if n == 0 { format!("<td>{}</td>", inline(c)) } else { cell("td", c) });
                }
                o.push_str("</tr>\n");
                i += 1;
            }
            o.push_str("</tbody></table></div>\n");
            continue;
        }
        if list_marker(l).is_some() {
            render_list(&lines, &mut i, &mut o);
            continue;
        }
        if t.starts_with('>') {
            let mut quote = Vec::new();
            while i < lines.len() && lines[i].trim().starts_with('>') {
                quote.push(lines[i].trim()[1..].trim_start());
                i += 1;
            }
            let inner = render(&quote.join("\n"));
            o.push_str(&format!("<blockquote>\n{}</blockquote>\n", inner.html));
            continue;
        }
        // A paragraph: lines up to a blank line or the start of another block.
        let mut para: Vec<&str> = Vec::new();
        while i < lines.len() {
            let x = lines[i];
            let xt = x.trim();
            if xt.is_empty() || xt.starts_with("```") || (xt.starts_with('#') && !para.is_empty() && xt.contains("# ")) || (xt.starts_with('|') && i + 1 < lines.len() && is_table_sep(lines[i + 1])) || (list_marker(x).is_some() && !para.is_empty()) || xt.starts_with('>') {
                break;
            }
            para.push(x);
            i += 1;
        }
        let mut html = String::new();
        for (n, p) in para.iter().enumerate() {
            let hard = p.ends_with("  ") && n + 1 < para.len();
            html.push_str(&inline(p.trim()));
            if hard {
                html.push_str("<br>\n");
            } else if n + 1 < para.len() {
                html.push('\n');
            }
        }
        let class = if html.starts_with("<em>Checked:") && html.ends_with("</em>") { " class=\"checked\"" } else { "" };
        o.push_str(&format!("<p{class}>{html}</p>\n"));
    }
    Rendered { html: o, headings }
}
