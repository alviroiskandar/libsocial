# c-api

The C API, its manual pages and example programs in both languages.

## Why

The C API is the stable one, and the way to libsocial for programs that
are not written in C++.

## Scope

- `<libsocial/libsocial.h>` over the C++ API (design.md section 3, C).
- `man/`: `libsocial.3` as an overview, and a page or an alias for every
  function; `make check-man` compares them with the header and has groff
  check them.
- `make check-symbols`: the library exports what the headers declare
  and nothing else.
- `examples/fetch.c` and `examples/fetch.cpp`, built by `make ci`
  against the installed library.

## Depends on

- `client-core`
- `save-post`

## Done when

- A test written in C fetches and saves a post from a local stand-in.
- `man -l man/libsocial_fetch.3` reads well; `docs/api.md` covers the C
  API.
