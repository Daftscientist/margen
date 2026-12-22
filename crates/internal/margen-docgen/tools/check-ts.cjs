// Parses TypeScript files with the TypeScript compiler's own parser and reports syntax errors: the docs workflow
// runs it over the generated declarations (generated/editor/typescript) and every Bun example.
//
//     node tools/check-ts.cjs <typescript module path> <file>...
//
// Only syntax is checked. A declaration file (.d.ts) has no output to transpile, so every file is parsed with
// createSourceFile and its parse diagnostics are read; types are not checked, because an example uses objects (an
// element, an event) that the reader already has and that the example does not declare.
"use strict";
const fs = require("fs");
const ts = require(process.argv[2]);
let failed = 0;
for (const file of process.argv.slice(3)) {
  const source = ts.createSourceFile(file, fs.readFileSync(file, "utf8"), ts.ScriptTarget.ES2022, true, ts.ScriptKind.TS);
  for (const d of source.parseDiagnostics || []) {
    failed++;
    const pos = source.getLineAndCharacterOfPosition(d.start || 0);
    console.error(`${file}:${pos.line + 1}:${pos.character + 1}: ${ts.flattenDiagnosticMessageText(d.messageText, "\n")}`);
  }
}
console.log(`${process.argv.length - 3} files parsed, ${failed} errors`);
process.exit(failed ? 1 : 0);
