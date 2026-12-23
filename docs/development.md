# Development

How to build and test libsocial. The design and its conventions are in
[design.md](design.md); the workflow is its section 8,
[design/08-development.md](design/08-development.md).

## Requirements

| | Tested with |
|---|---|
| a C++17 compiler | GCC 11.4, Clang 23 |
| CMake, at least 3.22 | 3.22.1 |
| GoogleTest, for the tests | 1.11 |
| Python 3, for the checks of the documentation | 3.10 |

On Debian and Ubuntu:

```bash
sudo apt install build-essential cmake libgtest-dev pkg-config python3
```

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
