// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * The static part of web-platform-tests' server, for the pages that load files (page.js, --load): which file of the checkout a
 * URL names, with which headers, and what `.sub.` files say once the server has filled them in.
 */

const fs = require('fs');
const path = require('path');

const HOST = 'web-platform.test';
const OTHER_HOST = 'not-web-platform.test';
// The ports of the server's default configuration (tools/serve/serve.py). `http` has two, so that a test can use another one.
const PORTS = { http: ['8000', '8001'], 'http-local': ['8082'], https: ['8443', '8444'], ws: ['8666'], wss: ['8667'], h2: ['9000'] };

const TYPES = {
  '.css': 'text/css', '.html': 'text/html', '.htm': 'text/html', '.xhtml': 'application/xhtml+xml', '.xht': 'application/xhtml+xml',
  '.js': 'text/javascript', '.json': 'application/json', '.txt': 'text/plain', '.xml': 'text/xml',
  '.png': 'image/png', '.gif': 'image/gif', '.jpg': 'image/jpeg', '.jpeg': 'image/jpeg', '.svg': 'image/svg+xml',
  '.webp': 'image/webp', '.ico': 'image/x-icon', '.bmp': 'image/bmp',
  '.ttf': 'font/ttf', '.otf': 'font/otf', '.woff': 'font/woff', '.woff2': 'font/woff2',
};

function subdomain(name) {
  // The two names with other letters than ASCII's are given as the server gives them, in Punycode.
  return new URL('http://' + name + '.' + HOST).hostname.slice(0, -HOST.length - 1);
}

/** The text of a `.sub.` file as the server sends it for a request of `url`. A template this does not know stays. */
function fillIn(text, url) {
  return text.replace(/\{\{([^{}]*)\}\}/g, (whole, expression) => {
    const [, name, rest] = /^\s*(?:\$\w+:)?([\w-]+)(.*?)\s*$/.exec(expression) || [];
    const keys = [...(rest || '').matchAll(/\[([^\]]*)\]/g)].map((m) => m[1]);
    switch (name) {
      case 'host': return HOST;
      case 'domains': return keys[0] ? subdomain(keys[0]) + '.' + HOST : HOST;
      case 'hosts': {
        const host = keys[0] === 'alt' ? OTHER_HOST : HOST;
        return keys[1] ? subdomain(keys[1]) + '.' + host : host;
      }
      case 'ports': return (PORTS[keys[0]] || [])[Number(keys[1])] || whole;
      case 'GET': return url.searchParams.get(keys[0]) || '';
      case 'location': return { server: url.origin, scheme: url.protocol.slice(0, -1), host: url.host, hostname: url.hostname, port: url.port, path: url.pathname, query: url.search }[keys[0]] ?? whole;
      default: return whole;
    }
  });
}

/** The headers a `.headers` file gives (or `.sub.headers`, filled in), as [name, value]. */
function headersBeside(file, url) {
  const headers = [];
  for (const directory of [path.join(path.dirname(file), '__dir__'), file]) {
    for (const [ending, filled] of [['.headers', false], ['.sub.headers', true]]) {
      if (!fs.existsSync(directory + ending)) continue;
      const text = fs.readFileSync(directory + ending, 'utf8');
      for (const line of (filled ? fillIn(text, url) : text).split(/\r?\n/)) {
        const colon = line.indexOf(':');
        if (colon > 0) headers.push([line.slice(0, colon).trim(), line.slice(colon + 1).trim()]);
      }
    }
  }
  return headers;
}

/** The server's answer for a URL (runtime.js, loadHook), or null when it needs the real server. */
function serve(root, address) {
  const url = new URL(address);
  const known = [HOST, OTHER_HOST].some((host) => url.hostname === host || url.hostname.endsWith('.' + host));
  if (!known || !/^https?:$/.test(url.protocol) || url.searchParams.has('pipe')) return null;
  const file = path.join(root, decodeURIComponent(url.pathname));
  if (!file.startsWith(path.resolve(root) + path.sep) || /\.(py|asis)$/.test(file)) return null;
  if (!fs.existsSync(file) || !fs.statSync(file).isFile()) return { status: 404, headers: [['Content-Type', 'text/plain']], body: Buffer.from('not found') };
  const own = headersBeside(file, url);
  const headers = own.some(([name]) => name.toLowerCase() === 'content-type') ? own
    : [['Content-Type', TYPES[path.extname(file).toLowerCase()] || 'application/octet-stream'], ...own];
  let body = fs.readFileSync(file);
  if (path.basename(file).includes('.sub.')) body = Buffer.from(fillIn(body.toString('utf8'), url));
  return { status: 200, headers, body };
}

module.exports = { serve, fillIn };
