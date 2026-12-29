// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

export abstract class Engine {
}

export class Style extends Engine {}

export class Window {
  constructor(init?: WindowInit);
  readonly document: Document;
}
