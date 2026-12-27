# Decision log: 2026-12-28, an HTTP client made with crnet

A platform can tell a program from a browser by the TLS handshake and by
how it speaks HTTP/2, whatever the headers say. The decision of
[2026-12-23](2026-12-23-browser-like-headers.md) left it at the headers.
For programs that need more there is now a client made with crnet, which
is the network stack of Chromium and so does not imitate Chrome's
handshake but makes it. It is off by default: it needs a library that has
to be built from Chromium's sources.

What was measured is crnet 0.36.0, with Chromium 155.

- **The caller's headers, not crnet's.** crnet can fill in all that
  Chrome sends for a page: five headers more than the modules have, and
  an `Accept` that asks for AVIF and WebP, to which a server could answer
  with another file than the photo that was uploaded.
  Which headers a platform is asked with is its module's business. So
  crnet's raw mode is used, which adds none, and the two that Chromium
  adds by itself are taken away.
- **Except for the version of Chrome.** The modules' `User-Agent` names a
  version, and the handshake is that of another one. Chrome's handshake
  does change between versions, so that a server can see that one of the
  two is not true, which no real browser shows it. The client therefore
  puts its own version into a `User-Agent` that is Chrome's. A newer
  version in the modules would only last until the next one of crnet. Any
  other `User-Agent` stays as it is, for it belongs to a program that
  wants to be known by it.
- **Loaded, not linked.** With crnet linked to `libsocial.so`, a program
  aborted right after it had made the client, with glibc 2.35. Chromium
  has a function `close()` of its own that looks for the C library's in
  the libraries that come after its own, and in a program that is linked
  to libsocial the C library comes before. A library that is loaded with
  `dlopen()` has an order of its own, with itself at the front. It also
  means that a program which never asks for this client does not load
  Chromium. The price is a list of the functions that are used, and that
  a missing library shows when the client is made, not when the program
  starts.
- **No requests but the caller's.** Chromium fetches certificates that a
  server left out from the address that the server's certificate names,
  before it knows whether to trust it, and not through the proxy of the
  request. Nothing in crnet turns that off. The client's own proxy is
  therefore one that does not exist, and each request names the real one,
  or none. The other way was to let each client of crnet resolve one host
  only, at the price of a client and its thread for each host.
- **HTTP/3 stays on.** Chrome uses it wherever it is offered. The other
  end can be at another address, but has to prove that it is the host.
- **The blocking interface.** crnet also has callbacks and a queue. The
  callbacks run on its network thread, where the sink must not be called,
  and the queue holds whole bodies in memory.
- **Not built by libsocial.** Fetching Chromium in someone's build is
  out of the question at 35 GB.
