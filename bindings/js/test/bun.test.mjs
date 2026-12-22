// Checks of what is particular to the Bun backend, under Bun: bun test/bun.test.mjs (with MARGEN_LIBRARY set).
// The behaviour every language shares is in conformance.mjs; this file is about how the package loads.

import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const here = path.dirname(fileURLToPath(import.meta.url));
const library = process.env.MARGEN_LIBRARY;
assert.ok(library, 'MARGEN_LIBRARY must name the library (the test double)');
assert.ok(process.versions.bun, 'this file runs under Bun');

let passed = 0;
function check(name, body) {
  try {
    body();
  } catch (error) {
    console.error(`FAILED ${name}`);
    throw error;
  }
  passed += 1;
  console.log(`ok ${name}`);
}

check('Bun picks the bun:ffi backend by itself', () => {
  const margen = require('../lib');
  assert.equal(margen.backend(), 'bun');
  const document = new margen.Window().document;
  const div = document.createElement('div');
  div.classList.add('card', 'wide');
  assert.equal(div.classList.value, 'card wide');
  assert.equal(div.tagName, 'DIV');
});

check('the generated classes are the ones Node uses', () => {
  // dom.js is one file for both backends; only the table under backends/ differs.
  const margen = require('../lib');
  const document = new margen.Window().document;
  assert.ok(document instanceof margen.Node);
  assert.ok(document instanceof margen.EventTarget);
});

check('a failing call throws the web platform error', () => {
  const margen = require('../lib');
  const document = new margen.Window().document;
  assert.throws(() => document.createElement('not a name'), (error) => error instanceof margen.DomException && error.name === 'InvalidCharacterError');
});

check('a program using the package still works after bun build --compile', () => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'margen-compile-'));
  try {
    const entry = path.join(directory, 'app.js');
    fs.writeFileSync(entry, `
      const margen = require(${JSON.stringify(path.join(here, '..', 'lib'))});
      const document = new margen.Window().document;
      const p = document.createElement('p');
      p.id = 'caf\\u00e9';
      document.appendChild(p);
      console.log(margen.backend() + ' ' + p.tagName + ' ' + p.id);
    `);
    const executable = path.join(directory, process.platform === 'win32' ? 'app.exe' : 'app');
    const built = Bun.spawnSync([process.execPath, 'build', '--compile', entry, '--outfile', executable]);
    assert.equal(built.exitCode, 0, built.stderr.toString());
    const ran = Bun.spawnSync([executable], { env: { ...process.env, MARGEN_LIBRARY: library } });
    assert.equal(ran.exitCode, 0, ran.stderr.toString());
    assert.equal(ran.stdout.toString().trim(), 'bun P café');
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
  }
});

check('MARGEN_BACKEND=node under Bun asks for the addon instead of failing quietly', () => {
  const ran = Bun.spawnSync(
    [process.execPath, '-e', "try { require(process.env.PACKAGE_LIB).load(); console.log('loaded') } catch (e) { console.log(e.message) }"],
    { env: { ...process.env, PACKAGE_LIB: path.join(here, '..', 'lib'), MARGEN_BACKEND: 'node', MARGEN_NODE_ADDON: path.join(os.tmpdir(), 'no-such-addon.node') } },
  );
  assert.match(ran.stdout.toString(), /MARGEN_NODE_ADDON|addon/);
});

check('an unknown MARGEN_BACKEND is refused', () => {
  const ran = Bun.spawnSync(
    [process.execPath, '-e', "try { require(process.env.PACKAGE_LIB).load() } catch (e) { console.log(e.message) }"],
    { env: { ...process.env, PACKAGE_LIB: path.join(here, '..', 'lib'), MARGEN_BACKEND: 'wasm' } },
  );
  assert.match(ran.stdout.toString(), /MARGEN_BACKEND/);
});

console.log(`bun: ${passed} checks passed`);
