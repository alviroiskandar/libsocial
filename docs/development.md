# Development

How to build and test libsocial. The design and its conventions are in
[design.md](design.md); the workflow is its section 8,
[design/08-development.md](design/08-development.md).

## Requirements

| | Tested with |
|---|---|
| a C++17 compiler | GCC 11 to 15, Clang 14 to 23 |
| CMake, at least 3.22 | 3.22 to 4.2 |
| libcurl with its headers | 7.81 to 8.18 |
| GoogleTest, for the tests | 1.11 |
| the `openssl` program, for a test that is skipped without it | 3.0 |
| Python 3, groff and man, for the checks | 3.10, 1.22, 2.10 |
| OpenSSL, at least 3.0, and zlib with their headers, only for `LIBSOCIAL_ASIO` | 3.0, 1.2.11 |
| Asio, at least 1.18.1, only for `LIBSOCIAL_ASIO`, which downloads it | 1.18.1, 1.40.0 |

On Debian and Ubuntu:

```bash
sudo apt install build-essential clang cmake git groff \
	libcurl4-openssl-dev libgtest-dev man-db openssl pkg-config python3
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
| `LIBSOCIAL_ASIO` | off | build the HTTP client made with Asio, see below |
| `LIBSOCIAL_ASIO_DIR` | `asio/` in the build directory | where Asio's headers are, or where its archive is or is downloaded to |
| `LIBSOCIAL_WERROR` | off | treat warnings as errors |
| `LIBSOCIAL_ASAN` | off | build with AddressSanitizer |
| `LIBSOCIAL_UBSAN` | off | build with UndefinedBehaviorSanitizer |

### The HTTP client made with Asio

`LIBSOCIAL_ASIO` adds a second HTTP client to the library, which a program
picks with `http_backend::asio`
([design/04-http.md](design/04-http.md), The Asio backend). It takes
OpenSSL and zlib, on Debian and Ubuntu:

```bash
sudo apt install libssl-dev zlib1g-dev
make build CMAKE_ARGS=-DLIBSOCIAL_ASIO=ON
```

[Asio](https://think-async.com/Asio/) itself is only headers. The first
build downloads the archive of one release and checks its SHA-256 sum;
both are named in `cmake/LibsocialAsio.cmake`. Instead,
`LIBSOCIAL_ASIO_DIR` can name

- a directory that has that archive, for a build without a network, or
- a directory that has `asio.hpp`, such as `/usr/include` with the package
  `libasio-dev`. It is taken as it is.

`make ci-asio` builds and tests the library with this client, once with GCC
and once with the sanitizers, installs it and checks its symbols. It is not
part of `make ci`.

## Checks

`make ci` runs all of them, and `make -j ci` side by side. `make help`
lists the targets. A commit should not go in before it passes.

GitHub runs `make ci` for every push to `master` and `dev` and for every
pull request, on the oldest and the newest Ubuntu that libsocial is tested
on (`.github/workflows/ci.yml`).

## Tests

Tests carry a label that says what they need: `unit` tests nothing,
`network` tests the loopback interface, and `live` tests the platforms
themselves. To run some of them:

```bash
ctest --test-dir build --label-regex unit
ctest --test-dir build --tests-regex version --verbose
```

## Live tests

`make test-live` fetches real posts. Only it notices when a platform has
changed, so run it before a release and when somebody reports
`layout_changed`. It sends some requests per link, a second apart.

The posts are described in a JSON file of your own, which should not go
into the repository, since a post is somebody's:

```json
[
  {
    "links": ["https://www.instagram.com/p/<code>/", "..."],
    "id": "<code>",
    "text": "<the whole text>",
    "media": [
      { "mime_type": "image/jpeg", "width": 3000, "height": 4000 },
      { "mime_type": "video/mp4" }
    ]
  }
]
```

    make test-live LIBSOCIAL_LIVE_POSTS=~/posts.json

All links of a post have to give the same post, complete, and the same
files. The size of a photo is read from the downloaded file. Good choices
are a post of each platform and kind that will stay, such as your own,
with every form of link. `"complete": false` is for posts that are
expected to lack something, and `"largest_video": true` for videos in
more than 720 pixels, whose size is checked too. With a `"username"` the
post is fetched with `find_username`, and the author has to have that one.
`"shared"` describes the post that it shares, by `id`, `text` and `media`.

## Releases

A release is an annotated and signed tag on `dev`, `vX.Y.Z`; `master`
stays where it is. The numbers are explained in design.md section 3,
Versions and the ABI. A published tag is never moved or used again: a
mistake is repaired by the next release.

1. Set the version in `CMakeLists.txt` and in the first lines of the
   manual pages. Raise `LIBSOCIAL_SOVERSION` if programs in C++ have to be
   built again.
2. Write `docs/changelog/vX.Y.Z.md` from the files under
   `docs/changelog/unreleased/`, delete those, and add the release to the
   top of the list in `docs/changelog.md`.
3. Run `make check-release TAG=vX.Y.Z`, `make -j ci` and `make test-live`,
   and commit.
4. When GitHub has passed the commit, tag it, check the tag, and push both:

```bash
scripts/check-release.py --message vX.Y.Z | git tag -s -F - vX.Y.Z
```

```bash
make check-release TAG=vX.Y.Z
```

```bash
git push origin dev vX.Y.Z
```
