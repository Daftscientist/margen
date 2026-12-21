// Parses TypeScript files with the TypeScript compiler's own parser and reports syntax errors: the docs workflow
// runs it over the generated declarations (generated/editor/typescript) and every Bun example.
//
//     node tools/check-ts.cjs <typescript module path> <file>...
"use strict";
const fs = require("fs");
const ts = require(process.argv[2]);
let failed = 0;
for (const file of process.argv.slice(3)) {
  const out = ts.transpileModule(fs.readFileSync(file, "utf8"), { fileName: file, reportDiagnostics: true, compilerOptions: { target: ts.ScriptTarget.ES2022 } });
  for (const d of out.diagnostics || []) {
    failed++;
    const pos = d.file && d.start !== undefined ? d.file.getLineAndCharacterOfPosition(d.start) : null;
    console.error(`${file}${pos ? `:${pos.line + 1}:${pos.character + 1}` : ""}: ${ts.flattenDiagnosticMessageText(d.messageText, "\n")}`);
  }
}
console.log(`${process.argv.length - 3} files parsed, ${failed} errors`);
process.exit(failed ? 1 : 0);
