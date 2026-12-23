// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * Makes a classic script's top-level declarations global, as a browser does for every `<script>` of a page.
 *
 * Bun evaluates a script given to `vm.runInThisContext` the way JavaScriptCore evaluates an indirect `eval`: its `var`
 * and function declarations become globals, but its top-level `let`, `const` and `class` declarations stay inside that
 * one script, and a script that starts with `'use strict'` keeps its functions to itself as well. In a browser all of
 * them are shared by the page's scripts (a test page defines helpers in one script and uses them in the next). So the
 * top level of each script is rewritten before it runs:
 *
 *  - `let x` and `const x` at the top level become `var x`, and `class X {` becomes `var X = class X {`;
 *  - a leading `'use strict'` directive is removed.
 *
 * What changes: a top-level `const` can be reassigned and the top-level bindings have no temporal dead zone, and code
 * of a `'use strict'` script runs in sloppy mode. Those are tests of the JavaScript language, which Margen leaves to the
 * JavaScript engine; the DOM behaves the same. Only the top level (brace depth 0) is touched; strings, comments,
 * template literals and regular expression literals are skipped, so text inside them is never changed.
 */

const IDENT = /[A-Za-z0-9_$]/;
// After these, a `/` starts a regular expression literal rather than a division.
const REGEX_AFTER = new Set(['(', ',', '=', ':', '[', '!', '&', '|', '?', '{', '}', ';', '+', '-', '*', '%', '<', '>', '~', '^', '']);
const REGEX_KEYWORDS = new Set(['return', 'typeof', 'instanceof', 'in', 'of', 'new', 'delete', 'void', 'throw', 'case', 'do', 'else', 'yield', 'await']);

function rewrite(code) {
  let out = '';
  let i = 0;
  let depth = 0;          // brace, bracket and parenthesis depth
  let lastToken = '';     // the last significant character or word, to tell a regex from a division
  let atStatementStart = true;
  const n = code.length;
  const directive = /^(\s|\/\/[^\n]*\n|\/\*[\s\S]*?\*\/)*(['"])use strict\2;?/.exec(code);
  if (directive) {
    out = code.slice(0, directive.index) + directive[0].replace(/(['"])use strict\1;?/, '');
    i = directive[0].length;
  }
  while (i < n) {
    const c = code[i];
    const next = code[i + 1];
    if (c === '/' && next === '/') {
      const end = code.indexOf('\n', i);
      const stop = end < 0 ? n : end;
      out += code.slice(i, stop);
      i = stop;
      continue;
    }
    if (c === '/' && next === '*') {
      const end = code.indexOf('*/', i + 2);
      const stop = end < 0 ? n : end + 2;
      out += code.slice(i, stop);
      i = stop;
      continue;
    }
    if (c === '"' || c === "'") {
      const stop = skipString(code, i, c);
      out += code.slice(i, stop);
      i = stop;
      lastToken = 'x';
      atStatementStart = false;
      continue;
    }
    if (c === '`') {
      const stop = skipTemplate(code, i);
      out += code.slice(i, stop);
      i = stop;
      lastToken = 'x';
      atStatementStart = false;
      continue;
    }
    if (c === '/' && (REGEX_AFTER.has(lastToken) || REGEX_KEYWORDS.has(lastToken))) {
      const stop = skipRegex(code, i);
      out += code.slice(i, stop);
      i = stop;
      lastToken = 'x';
      atStatementStart = false;
      continue;
    }
    if (IDENT.test(c) && !(i > 0 && IDENT.test(code[i - 1]))) {
      let j = i;
      while (j < n && IDENT.test(code[j])) j++;
      const word = code.slice(i, j);
      if (depth === 0 && atStatementStart && (word === 'let' || word === 'const') && /^\s+[A-Za-z_$[{]/.test(code.slice(j, j + 2))) {
        out += 'var';
        i = j;
        lastToken = 'var';
        atStatementStart = false;
        continue;
      }
      if (depth === 0 && atStatementStart && word === 'class') {
        const m = /^\s+([A-Za-z_$][\w$]*)/.exec(code.slice(j));
        if (m) {
          out += `var ${m[1]} = class`;
          i = j;
          lastToken = 'class';
          atStatementStart = false;
          continue;
        }
      }
      out += word;
      i = j;
      lastToken = word;
      atStatementStart = false;
      continue;
    }
    if (c === '{' || c === '(' || c === '[') depth++;
    if (c === '}' || c === ')' || c === ']') depth = Math.max(0, depth - 1);
    if (!/\s/.test(c)) {
      lastToken = c;
      atStatementStart = (c === ';' || c === '}') && depth === 0;
    } else if (c === '\n' && depth === 0 && (lastToken === ';' || lastToken === '}' || lastToken === ')' || /\w/.test(lastToken))) {
      // A line break at the top level may end a statement (automatic semicolon insertion).
      atStatementStart = true;
    }
    out += c;
    i++;
  }
  return out;
}

function skipString(code, i, quote) {
  let j = i + 1;
  while (j < code.length && code[j] !== quote) {
    if (code[j] === '\\') j++;
    else if (code[j] === '\n') break;
    j++;
  }
  return j + 1;
}

function skipTemplate(code, i) {
  let j = i + 1;
  while (j < code.length && code[j] !== '`') {
    if (code[j] === '\\') { j += 2; continue; }
    if (code[j] === '$' && code[j + 1] === '{') {
      // An expression inside the template: skip to its matching brace, minding nested strings and templates.
      let depth = 1;
      j += 2;
      while (j < code.length && depth > 0) {
        const c = code[j];
        if (c === '"' || c === "'") { j = skipString(code, j, c); continue; }
        if (c === '`') { j = skipTemplate(code, j); continue; }
        if (c === '{') depth++;
        if (c === '}') depth--;
        j++;
      }
      continue;
    }
    j++;
  }
  return j + 1;
}

function skipRegex(code, i) {
  let j = i + 1;
  let inClass = false;
  while (j < code.length) {
    const c = code[j];
    if (c === '\\') { j += 2; continue; }
    if (c === '\n') return i + 1;   // not a regex after all: leave the slash as it is
    if (c === '[') inClass = true;
    else if (c === ']') inClass = false;
    else if (c === '/' && !inClass) break;
    j++;
  }
  j++;
  while (j < code.length && IDENT.test(code[j])) j++;
  return j;
}

module.exports = { rewrite };

if (require.main === module) {
  // Self-test: node classic.js --selftest (or bun).
  const cases = [
    ["const a = 1;\nlet b = 2;\nclass C {}\n", "var a = 1;\nvar b = 2;\nvar C = class C {}\n"],
    ["'use strict';\nfunction f() { const x = 1; }\n", "\nfunction f() { const x = 1; }\n"],
    ["const s = 'let x'; // const y\nconst r = /const z/g;\n", "var s = 'let x'; // const y\nvar r = /const z/g;\n"],
    ["const t = `a ${ {b: 1}.b } const c`;\nif (x) { let y = 1; }\n", "var t = `a ${ {b: 1}.b } const c`;\nif (x) { let y = 1; }\n"],
    ["for (const x of y) {}\nconst [p, q] = r;\n", "for (const x of y) {}\nvar [p, q] = r;\n"],
    ["a = b / c; const d = e / f;\n", "a = b / c; var d = e / f;\n"],
  ];
  let failed = 0;
  for (const [input, want] of cases) {
    const got = rewrite(input);
    if (got !== want) { failed++; console.log('FAIL\n' + JSON.stringify(input) + '\n got  ' + JSON.stringify(got) + '\n want ' + JSON.stringify(want)); }
  }
  console.log(failed ? `classic.js selftest: ${failed} failed` : 'classic.js selftest: ok');
  process.exit(failed ? 1 : 0);
}
