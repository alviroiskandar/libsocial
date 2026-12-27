# 8. Development workflow

Development happens on the `dev` branch.

README.md stays short: what libsocial is, its state, a quick start and
links. The documentation lives under `docs/`: `development.md`
(building, options, tests), `api.md` (both APIs, with examples),
`platforms.md` (an index of the platforms' files), `changelog.md`,
`TODO.md`, and the design. A change that alters what they describe
updates them in the same series.

The code is C++17: tabs, 80 columns, `snake_case` for types, functions
and variables, `kCamelCase` for constants. Every file starts with its
SPDX license line and copyright line. Comments say why.

### The build

CMake builds everything, and `make` in the root is a shorthand for the
usual commands. Warnings are errors in `make ci`, not for users, whose
compilers may know warnings ours do not.

simdjson's two release files are downloaded at the first configuration
and checked against their SHA-256 sums. `LIBSOCIAL_SIMDJSON_DIR` names a
directory that has them already, for builds without a network.

### Tests

- **unit**: no sockets. The platforms are tested on fixtures, through an
  HTTP client that answers from files and records what it was asked.
- **network**: the HTTP backends that were built against a server on the loopback
  interface, on a port the system picks. They work offline.
- **live**: the platforms themselves, only on request (`make
  test-live`). The links come from environment variables, not from the
  repository: a post is somebody's. They are the only tests that notice
  when a platform changes, and are run before a release and whenever a
  user reports `layout_changed`.

`make ci` builds with GCC and Clang, runs the unit and network tests,
runs them again with AddressSanitizer and UndefinedBehaviorSanitizer, and
without the parts of the library that can be left out,
installs the library and builds the examples against it, and checks the
documentation, the manual pages, the exported symbols and the commit
messages. GitHub Actions run the same command, and `make ci-asio` for the
Asio backend, for every push and pull
request, on the oldest and the newest supported Ubuntu, so that what
fails there fails anywhere. The live tests are not part of it: the
platforms would see a data center's requests, and a change of theirs
would fail an unrelated commit.

### Fixtures

A fixture is a page as a platform served it, cut down by hand to what
its test needs. Names, IDs, texts and addresses are replaced by made-up
ones, and the signatures and tokens in it are removed: the pages hold
other people's posts and data of the session they were served to. What
is kept is the structure, including the objects that look like the post
and are not it.
