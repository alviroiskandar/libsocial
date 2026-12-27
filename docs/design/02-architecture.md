# 2. Architecture

### Layers

```
   program in C                     program in C++
        |                                 |
        v                                 |
  +-------------+                         |
  |    C API    |                         |
  | libsocial.h |                         |
  +------+------+                         |
         |                                |
         v                                v
  +-------------------------------------------------+
  |                     C++ API                     |
  |         libsocial.hpp: client, post, error      |
  +------+-----------------------------------+------+
         | fetch                             | save
         v                                   v
  +----------------+                 +----------------+
  | platform table |                 |     saving     |
  +--+----------+--+                 | names, types,  |
     |          |                    | metadata file  |
     v          v                    +-------+--------+
 +--------+ +---------+                      |
 |Facebook| |Instagram|  ...                 |
 +---+----+ +----+----+                      |
     |           |                           |
     v           v                           v
  +-------------------------------------------------+
  |  fetcher: redirects, allowed hosts, size limits |
  +------------------------+------------------------+
                           v
  +-------------------------------------------------+
  | http_client (interface)                         |
  |   libcurl backend, or one the program brings    |
  +-------------------------------------------------+
```

Each layer knows only the one below it. The C API wraps the C++ API and
adds nothing to it. The platform modules are the only code that knows a
platform's hosts, URL forms and pages; the fetcher is the only code
that talks to an HTTP client.

### A call, step by step

`fetch(link)`:

1. The link is parsed into a URL. The platform table finds the module
   that takes it, without any request. A link no module takes fails
   here.
2. The module asks for the pages it needs through the fetcher, with the
   request headers and the allowed hosts of its platform.
3. It finds the post in the page and fills a `post`: a plain value that
   refers to nothing else. The media are named by URL and not
   downloaded yet.

`save(post, directory)`:

1. Each media file is downloaded through the fetcher into a temporary
   file in the directory, its type read from its first bytes. For a platform
   that works by way of yt-dlp, that program downloads it into a temporary
   directory there.
2. When all of them are there, they get their names, followed by the
   caption and, last, the metadata file.

Fetching and saving are separate so that a program can look at a post,
or keep only its text, without downloading its media.

### Source tree

```
include/libsocial/       the public headers
src/libsocial/           client, saving, the C API
src/libsocial/http/      the fetcher and the libcurl backend
src/libsocial/platform/  the module interface and the table
src/libsocial/platform/facebook/, instagram/, threads/, x/, youtube/
src/libsocial/platform/meta/  what Instagram and Threads share
src/libsocial/media/     joining picture and sound
src/libsocial/ytdlp/     running yt-dlp and reading its errors
src/libsocial/util/      URLs, HTML, JSON, times, file types, processes
tests/                   unit/, network/, live/ and fixtures/
examples/                programs in C and C++
man/                     manual pages of the C API
cmake/                   compiler flags, simdjson, installation
scripts/                 checks of the documentation and the commits
docs/                    this design, TODO.md, the guides
```

### Dependencies

| Need | Choice | Why |
|---|---|---|
| HTTP and TLS | libcurl | everywhere, HTTP/2, handles proxies and certificates as the system does; behind an interface (section 4) |
| HTTP like Chrome's, as an option | crnet, loaded when it is asked for | Chromium's network stack behind a C API; nothing else makes Chrome's TLS and HTTP/2 handshakes as exactly (section 4, The crnet backend) |
| JSON | simdjson, compiled in | the pages hold hundreds of kilobytes of JSON; strict, fast, and hardened against hostile input |
| HTML | a scanner of our own | only start tags, attributes and the text of `script` elements are read; a tree would be built to be thrown away |
| Tests | GoogleTest | packaged everywhere, needed only to build the tests |

libcurl is the only library a program that uses libsocial has to have
beside the C++ runtime. That is so with the crnet backend too, which
needs `libcrnet.so` only when a program asks for it. yt-dlp is a program
and not a library, and only platforms that the program has to enable need it
(section 10). simdjson is pinned by the hash of its release
files, compiled into `libsocial.so` and not visible outside it. Its notices, in
`COPYING.simdjson`, are installed with the library; a new version of
simdjson may need others.

### Threads

A `client` is used by one thread at a time; any number of clients work
side by side. A `post` is a value and belongs to whoever holds it. The
library starts no threads, and a call returns when its work is done. The
one exception is the crnet backend, whose network stack has threads of
its own (section 4, The crnet backend).
Programs that want several downloads at once use several clients.
