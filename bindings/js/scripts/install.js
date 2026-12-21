'use strict';

// Runs when the package is installed. Bun calls the library through bun:ffi and needs nothing built, so only the
// Node-API addon for Node is built here, and only when Node is what installs. MARGEN_SKIP_ADDON=1 skips it too (for a
// machine that builds the addon some other way, or only uses Bun).

const { spawnSync } = require('node:child_process');
const path = require('node:path');

const installedByBun = /\bbun\//.test(process.env.npm_config_user_agent || '') || process.versions.bun !== undefined;
if (installedByBun || process.env.MARGEN_SKIP_ADDON) {
  console.log('margen: no addon to build (Bun uses bun:ffi; for Node build it with build.sh when you need it)');
  process.exit(0);
}
const result = spawnSync('node-gyp', ['rebuild'], { cwd: path.join(__dirname, '..'), stdio: 'inherit', shell: true });
process.exit(result.status === null ? 1 : result.status);
