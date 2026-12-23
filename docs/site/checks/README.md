# Checks in a browser

These open the built site in headless Chrome. They need Node 22 and Chrome (`CHROME` names another program) and nothing
from npm. The site is served under `/margen/`, as on GitHub Pages.

```sh
node docs/site/checks/phone.mjs target/margen-docs 390 320 768 200   # every page fits these widths
node docs/site/checks/use.mjs target/margen-docs                     # menus, search, languages, themes, demo, keyboard
node docs/site/checks/shots.mjs target/margen-docs target/shots      # pictures to look at
```

`phone.mjs` fails if a page is wider than the screen, if something sticks out of it, if a target is smaller than 44
pixels, or if a page asks for a file that is not there. It also opens the search, the menu and the languages, down to
200 pixels, and fails if one of them is too wide. 200 pixels is a phone whose reader has doubled the size of
everything.

The [docs workflow](../../../.github/workflows/docs.yml) runs all three on every push. Its run page has the pictures to
download, under "screenshots".

## Ask a reader

No program can tell whether a page is clear. After a large change, give the built site, and nothing else, to somebody
who has never seen Margen: a person, or an agent in a folder of its own with the engine installed. An agent without tools
works too: paste the pages it asks for, run its programs, and send back what they print. Once per language:

> Write a program that opens `<ul id=list class=fruit><li>Lemon</li><li>Plum</li></ul>`, adds a class, an attribute and
> an item, reads them back and prints them. Run it. Then list every page you read, every failed run and why, and every
> word on the site that slowed you down or made you guess.

Fix the pages, not the reader.
