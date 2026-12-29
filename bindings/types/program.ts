// A program against the package's types, checked by `check.sh` with `tsc --strict`; it is never run. Each `@ts-expect-error` is
// a mistake the types must catch: tsc fails if a line after one has no error.

import { Window, Event, NodeFilter, HTMLElement, HTMLInputElement } from 'margen';
import { Style, CSSStyleSheet, type CSSStyleSheetInit } from 'margen/cssstyle';
import { Layout } from 'margen/boxlayout';
import { Load, Controls, Recording, LoadError } from 'margen/loader';

const window = new Window({ html: '<p>', engines: [new Style(), new Layout()], colorScheme: 'dark' });
const { document } = window;
const card = document.querySelector<HTMLElement>('.card')!;

// Elements, attributes and lists
const input = document.querySelector<HTMLInputElement>('input');
if (input) input.value = 'x';
card.append('text', document.createElement('p'));
card.textContent = null;
card.dataset.status = 'online';
const status: string | undefined = card.dataset.status;
const names: string[] = [...card.children].map((child) => child.tagName);
const later: Promise<string | null> = card.getAttributeAsync('id');

// Listeners and filters
card.addEventListener('click', (event) => { event.preventDefault(); }, { once: true });
card.addEventListener('click', { handleEvent(event) { event.type.length; } }, true);
card.dispatchEvent(new Event('click', { bubbles: true }));
document.createTreeWalker(card, NodeFilter.SHOW_ELEMENT, () => NodeFilter.FILTER_ACCEPT);

// Styles
card.style.backgroundColor = 'red';
const color: string = window.getComputedStyle(card).backgroundColor;
const init: CSSStyleSheetInit = { media: 'print' };
card.style = 'color: red';
card.classList = 'card active';
new CSSStyleSheet(document, init);

// Loading
const answer = { status: 200, headers: new Map<string, string>([['content-type', 'text/css']]), arrayBuffer: async () => new ArrayBuffer(0) };
const record = new Recording();
const controls = new Controls((request) => {
  if (request.kind === 'font') throw new LoadError('no fonts today', 'refused');
  return request.headers.has('accept') ? answer : Promise.resolve(answer);
}, { deny: [{ host: '*.example' }], limits: { requests: 10, pageTimeout: null }, record });
const page = new Window({ engines: [new Style(), new Load(controls, { csp: false }), new Load(record.replay())] });
const loaded: Promise<void> = page.loaded();
page.addEventListener('load', () => { controls.log[0]?.url.length; });
page.hasEngine(Load);
Recording.load(record.save());

// @ts-expect-error a hook returns a response
new Load(() => 'body');
// @ts-expect-error there is no such kind of request
new Controls(() => answer, { deny: [{ kind: 'script' }] });
// @ts-expect-error a number is no node
card.appendChild(5);
// @ts-expect-error a style is assigned as text
card.style = 5;
// @ts-expect-error there is no such member
card.nothing;
// @ts-expect-error an unknown mode
card.attachShadow({ mode: 'ajar' });
// @ts-expect-error a page cannot construct one either
new HTMLInputElement();
