# Decision log: 2026-12-23, simdjson for JSON, a scanner for HTML

- **JSON: simdjson**, its single-file release pinned by SHA-256 and
  compiled in. Parsing data from the network is no place for a parser of
  our own. It checks the encoding and the grammar strictly, bounds the
  nesting, and its document can be walked freely, which finding a post
  by its ID needs. nlohmann/json would have been a little simpler to
  use, but parses many times slower. A package of the distribution
  would be one more thing to install, in whichever version it has.
- **HTML: a scanner of our own.** The library needs the attributes of
  start tags (`meta`, `a`) and the text of `script` elements, nothing of
  the tree. libxml2 would add a dependency to every program that uses
  the library, for a tree that is thrown away. The scanner is small
  enough to be tested completely, and reads through bounds-checked
  views.

Metadata files are written by a few functions of our own: writing JSON
is escaping strings.
