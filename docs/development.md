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
| [crnet](https://github.com/ammarfaizi2/crnet), at least 0.35, only with `LIBSOCIAL_CRNET` | 0.36.0 with Chromium 155 |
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
| `LIBSOCIAL_YTDLP` | on | support platforms that need the program yt-dlp, which is not needed to build; off, the library cannot start any program |
| `LIBSOCIAL_CRNET` | off | add the HTTP client made with crnet (The crnet client) |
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
part of `make ci`, but GitHub runs both.

## The crnet client

An HTTP client whose requests look like Chrome's down to the TLS
handshake (design.md section 4, The crnet backend). With
`-DLIBSOCIAL_CRNET=ON` the library has it beside libcurl's, and a program
asks for it with `make_http_client(http_backend::crnet)` or
`libsocial_client_set_http_backend()`.

It needs crnet, which no distribution has, and which is built from
Chromium's sources, on x86-64 Linux: about 35 GB to download, 5 GB more
to build, and one and a half hours of processor time. Take its branch
`dev`; `master` is an older version that lacks what is needed here.

```bash
git clone -b dev https://github.com/ammarfaizi2/crnet
cd crnet
CRNET_INSTALL_DEPS=1 scripts/fetch-chromium.sh	# uses sudo
cmake -S . -B build -G Ninja
cmake --build build
cmake --install build --prefix ~/crnet
strip --strip-unneeded ~/crnet/lib/libcrnet.so.0.*.*
```

What remains is one library, 128 MB large, or 27 MB after `strip`. When it
runs it needs NSS and GLib, on Debian and Ubuntu `libnss3` and
`libglib2.0-0`. Then, for libsocial:

```bash
cmake -S . -B build -DLIBSOCIAL_CRNET=ON -DCMAKE_PREFIX_PATH=~/crnet
```

`libsocial.so` is not linked to `libcrnet.so`, but loads it when a program
asks for this client. It looks beside itself, where crnet was when
libsocial was built, and where the system looks for libraries.
`make_http_client()` returns `nullptr` when it is not found.
AddressSanitizer has a `dlopen()` that finds only the last: programs built
with it need `LD_LIBRARY_PATH`. libsocial's own code can be checked with
the sanitizers; `libcrnet.so` is a release build that they do not see
into.

`CMAKE_PREFIX_PATH=~/crnet make ci-crnet` builds and tests with it, also
with the sanitizers, and checks an installed tree. It is not part of
`make ci`.

Whoever passes on `libcrnet.so` has to add crnet's license and the notices
of what Chromium contains; crnet's README says how to get them. libsocial
contains nothing of either.

## Checks

`make ci` runs all of them, and `make -j ci` side by side. `make help`
lists the targets. A commit should not go in before it passes.

GitHub runs `make ci` and `make ci-asio` for every push to `master` and `dev`
and for every pull request, on the oldest and the newest Ubuntu that libsocial is tested
on (`.github/workflows/ci.yml`).

## Tests

Tests carry a label that says what they need: `unit` tests nothing,
`network` tests the loopback interface, and `live` tests the platforms
themselves. To run some of them:

```bash
ctest --test-dir build --label-regex unit
ctest --test-dir build --tests-regex version --verbose
```

`test_real_ytdlp` runs the yt-dlp that is installed, or that the environment
variable `LIBSOCIAL_TEST_YTDLP` names, against a server on the loopback
interface, and is skipped without one. Run it with a new version of yt-dlp:
it notices when an option or an output that libsocial relies on has changed.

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

A video on YouTube has a `"title"` as well, and
`"ytdlp": {"js_runtime": "node", "cookies": "<file>"}` with whatever yt-dlp
needs to get at it: `path`, `format`, `cookies`, `proxy`, `js_runtime`,
`ffmpeg` and `arguments` as in `ytdlp_options`.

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
