// A program against the package's types, checked by `check.sh` with `tsc --strict`; it is never run. Each `@ts-expect-error` is
// a mistake the types must catch: tsc fails if a line after one has no error.

import { Window, Event, NodeFilter, HTMLElement, HTMLInputElement } from 'margen';
import { Style, CSSStyleSheet, type CSSStyleSheetInit } from 'margen/cssstyle';
import { Layout } from 'margen/boxlayout';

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
