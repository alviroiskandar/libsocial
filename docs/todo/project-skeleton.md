# project-skeleton

The CMake project that builds `libsocial.so` with nothing in it but its
version, tests it and installs it, and the files every repository needs.

## Why

Every other item adds code to this. Settling the names of the targets,
the export of symbols, the compiler flags and the way tests are added
once keeps the later items about their subject.

## Scope

- `CMakeLists.txt`: C++17, options `LIBSOCIAL_BUILD_TESTS`,
  `LIBSOCIAL_BUILD_EXAMPLES`, `LIBSOCIAL_WERROR`, `LIBSOCIAL_ASAN`,
  `LIBSOCIAL_UBSAN`; symbols hidden unless exported.
- `libsocial_version()` in both APIs' headers, from the version in
  `CMakeLists.txt`.
- Installation with a pkg-config file and a CMake package.
- GoogleTest and a first test; `make build`, `make test`, `make ci`.
- README.md, COPYING, `docs/development.md`, `docs/changelog.md`,
  `.gitignore`, `.editorconfig`.

## Design notes

- A CMake target named `libsocial` would build `liblibsocial.so`; it
  needs `OUTPUT_NAME social`.
- Hidden symbols are out of reach for tests that link the shared
  library, so the tests link the objects it is made of.
- CMake run inside the source tree would overwrite the `Makefile`, so
  the project refuses it.
- design.md section 8, The build.

## Depends on

Nothing.

## Done when

- `make ci` passes from a fresh clone.
- A program built with `pkg-config --cflags --libs libsocial`, and one
  built with `find_package(libsocial)`, print the version.
