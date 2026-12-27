# libsocial

libsocial is a C and C++ library that downloads the content of a social
media post: given a link to the post, it returns the text, the author,
the time and the media, and saves them to a directory.

## State

libsocial is young: until 1.0, its APIs may change between minor
versions. From C and C++, it fetches and saves

- Facebook: public posts with a text, photos and videos, also in groups;
- Instagram: public posts with photos and videos;
- Threads: public posts with a text, photos and videos;
- X: public posts with a text, photos and videos;
- YouTube: public videos, if the program allows it to run
  [yt-dlp](https://github.com/yt-dlp/yt-dlp), which has to be installed.

How libsocial is built and why is in [docs/design.md](docs/design.md);
what is left to build is in [docs/TODO.md](docs/TODO.md).

## Before you use it

Facebook's `robots.txt` prohibits collecting data through automated
means without Meta's written permission, and that of X disallows all
pages to programs. libsocial cannot give you a permission. Make sure
that you may download a post before you do, and expect that a platform
may block an address that it takes for a program.

libsocial fetches single posts that anybody can see without a login. It
does not log in, and does not crawl. For YouTube, a program can give yt-dlp
the cookies of an account.

## Quick start

With a C++17 compiler, CMake 3.22 and libcurl installed:

    cmake -S . -B build -DLIBSOCIAL_BUILD_TESTS=OFF
    cmake --build build --parallel
    sudo cmake --install build
    sudo ldconfig

`make test` builds the tests as well, which take GoogleTest, and runs
them.

A program then finds it with `pkg-config --cflags --libs libsocial`, or
in CMake:

    find_package(libsocial REQUIRED)
    target_link_libraries(program PRIVATE libsocial::libsocial)

`examples/` has the same small program in C and in C++, which shows a
post and saves it:

    build/examples/fetch_c <link> <directory>

## Documentation

- [docs/development.md](docs/development.md): building, the options and
  the tests.
- [docs/api.md](docs/api.md): how to use the library from a program; the
  C API has manual pages, `man libsocial`.
- [docs/platforms.md](docs/platforms.md): what libsocial knows of each
  platform.
- [docs/changelog.md](docs/changelog.md): the releases.
- [docs/design.md](docs/design.md): the design, its decisions and their
  reasons.
- [docs/TODO.md](docs/TODO.md): the open work, one item per file under
  docs/todo/.

## Contributing

Development happens on the `dev` branch. `make ci` runs every check
([docs/development.md](docs/development.md)), and
[docs/TODO.md](docs/TODO.md) explains how open work is tracked.

## License

LGPL-2.1-or-later; the text is in [COPYING](COPYING). The library contains
simdjson, under the notices in [COPYING.simdjson](COPYING.simdjson), which
have to go with every copy of the library.
