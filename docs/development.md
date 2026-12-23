# Development

How to build and test libsocial. The design and its conventions are in
[design.md](design.md); the workflow is its section 8,
[design/08-development.md](design/08-development.md).

## Requirements

| | Tested with |
|---|---|
| a C++17 compiler | GCC 11.4, Clang 23 |
| CMake, at least 3.22 | 3.22.1 |
| libcurl with its headers | 7.81 |
| GoogleTest, for the tests | 1.11 |
| the `openssl` program, for a test that is skipped without it | 3.0 |
| Python 3, groff and man, for the checks | 3.10, 1.22, 2.10 |

On Debian and Ubuntu:

```bash
sudo apt install build-essential cmake groff libcurl4-openssl-dev libgtest-dev man-db openssl pkg-config python3
```

The first build downloads two files of
[simdjson](https://github.com/simdjson/simdjson) and checks their
SHA-256 sums. To build without a network, put them into a directory and
name it with `LIBSOCIAL_SIMDJSON_DIR`; the version is in
`cmake/LibsocialSimdjson.cmake`.

## Building

`make build` builds in `build/`, `make test` builds and tests. They are
shorthands for:

```bash
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --label-exclude live --output-on-failure
```

Options for CMake, for example with `make build
CMAKE_ARGS=-DLIBSOCIAL_ASAN=ON`:

| Option | Default | Effect |
|---|---|---|
| `LIBSOCIAL_BUILD_TESTS` | on, off within another project | build the tests |
| `LIBSOCIAL_BUILD_EXAMPLES` | on, off within another project | build `examples/` |
| `LIBSOCIAL_SIMDJSON_DIR` | `simdjson/` in the build directory | where simdjson's files are, or are downloaded to |
| `LIBSOCIAL_WERROR` | off | treat warnings as errors |
| `LIBSOCIAL_ASAN` | off | build with AddressSanitizer |
| `LIBSOCIAL_UBSAN` | off | build with UndefinedBehaviorSanitizer |

## Checks

`make ci` runs all of them, and `make -j ci` side by side. `make help`
lists the targets. A commit should not go in before it passes.

## Tests

Tests carry a label that says what they need: `unit` tests nothing,
`network` tests the loopback interface, and `live` tests the platforms
themselves. To run some of them:

```bash
ctest --test-dir build --label-regex unit
ctest --test-dir build --tests-regex version --verbose
```
