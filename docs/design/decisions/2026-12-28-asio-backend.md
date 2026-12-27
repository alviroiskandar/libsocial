# Decision log: 2026-12-28, an optional HTTP client made with Asio

The library can be built with an HTTP client of its own, made with C++ Asio
and OpenSSL. It is an option, off by default, beside libcurl's. These are the
choices in it.

**Asio alone, not Boost.** The standalone Asio is headers only and has no
other dependency. Boost.Asio is the same code with a much larger package
around it.

**A pinned release, downloaded and checked.** Asio's code ends up inside
`libsocial.so`, as simdjson's does, so it is fetched in the same way: one
release, named with its SHA-256 sum. Every build then has the code that was
tested, and needs no package.

- Distributions have it as a package, but in versions years apart (Ubuntu
  22.04 has 1.18.1). To prefer one that happens to be installed would make
  the same command build different libraries on different machines.
- Distributions do want their own copy, though, and builds without a network
  need some copy. `LIBSOCIAL_ASIO_DIR` names one. 1.18.1 is tested as well.
- The archive is the one that GitHub makes from the release's tag. If GitHub
  ever packs it differently, the sum no longer matches: the build stops and
  says so.

**Nothing of Asio is visible.** By default Asio exports its symbols, more than
a hundred here. A program that uses another version of Asio would then share
functions with the library that do not fit together.
`ASIO_DISABLE_VISIBILITY` prevents that. The symbols are weak, which
`make check-symbols` leaves out, so `make ci-asio` looks for them itself.

**OpenSSL without Asio's `ssl::stream`.** OpenSSL reads from and writes to
buffers in memory, and the client moves the bytes between them and the
socket. `ssl::stream` does the same, but

- it keeps bytes that it has read ahead where nobody can see them. Then it is
  not known whether an answer was followed by something else, and such a
  connection must not be used again;
- one of its reads may be many reads from the socket, for which there would
  be only one timeout. A slow line would look like one that stands still.

**A thread of our own to look up names.** Asio's resolver uses a thread as
well, but one that the `io_context` waits for when it is destroyed.
A name server that does not answer would then hold up the program for as
long as `getaddrinfo()` likes, whatever the timeout says. The client's thread is
left alone instead, as libcurl's is.

- A DNS client over Asio would have a timeout, but not the system's answers:
  `/etc/hosts`, `nsswitch.conf` and everything behind them.
- `getaddrinfo_a()` exists only in glibc.
- To wait for the thread when the client is destroyed would only move the
  delay to there. The price of not waiting is that the library must not
  be unloaded, so it is linked with `-z nodelete`. Without that, a program
  crashed in a test that unloaded the library during a lookup.

**HTTP/1.1 only.** A client that asks for one page or file at a time gains
little from HTTP/2, which would need another library, or a second protocol
written here. The platforms do not seem to mind: on the same day, one post
each of Facebook, Instagram, Threads and X came out the same as with
libcurl, which speaks HTTP/2 to them, to the last byte of the photos and
videos.

**gzip and deflate.** Pages of a megabyte compress well, and zlib is
everywhere. brotli and zstd would each be another dependency.

**Strict with answers.** Where RFC 9112 lets a client choose between repairing
an answer and refusing it, it is refused: every repair is a second way to
read the same bytes. A server that libcurl puts up with may therefore be
refused here; none has been met.

Asio is under the Boost Software License 1.0, which asks for its text with
copies of the source, but not with compiled code. libsocial's source does not
contain Asio, so nothing has to be added to what is installed.
