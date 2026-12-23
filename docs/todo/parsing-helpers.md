# parsing-helpers

The internal helpers that read what comes from outside: URLs, HTML,
JSON, HTTP dates and the types of files.

## Why

The platform modules are about platforms. What they have in common,
reading untrusted text, belongs in one tested place.

## Scope

- `url`: strict parsing of absolute `http` and `https` URLs, path
  segments and query parameters, resolving a `Location`, percent
  encoding.
- `html`: a scanner for start tags, their attributes and the text of
  `script` elements, with character references decoded.
- `json`: simdjson, fetched and pinned, with a search for objects.
- `time`: the dates of HTTP headers, and times for the metadata file.
- `file_type`: types and extensions from the first bytes.

## Design notes

- design.md section 7, Untrusted input, lists what a URL may not hold.
- simdjson: the two files of its release, by SHA-256
  ([decision](../design/decisions/2026-12-23-json-and-html.md)).

## Depends on

- `project-skeleton`

## Done when

- Unit tests cover each helper, malformed input included, and pass under
  the sanitizers.
