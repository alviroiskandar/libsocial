# 4. HTTP

### The client interface

`<libsocial/http.hpp>` declares `http_client`, an abstract class with
one operation: make one request, a GET or a POST, and pass the body of the answer to
a sink as it arrives.

```cpp
class http_client {
public:
	virtual ~http_client(void);
	virtual error send(const http_request &req, http_sink &body,
			   http_response *res) = 0;
};
```

A backend fills the status and the headers of the response before it
passes on the first byte of the body, and stops when the sink returns an
error, returning that error. It makes one exchange and no more: it does
not follow redirects, keeps no cookies and does not try again. All of
that is the library's, once, above the interface, so that the rules of
this section hold whichever backend is used, and a backend stays small.

`client_options::http` takes a backend; without one a client makes a
libcurl backend of its own.

The library can have more than one. libcurl's is always there; each other
one is an option of the build that is off by default, so that nobody gets a
dependency that they do not use. The API is the same in every build:
`make_http_client()`, in C `libsocial_client_set_http_backend()`, names a
backend by a number, and `has_http_backend()` tells whether it is there. All
of them pass the same tests, `tests/network/test_http_backends.cpp`.

### Redirects

The fetcher (`src/libsocial/http/fetcher.hpp`) follows redirects
itself, at most eight in a row. Before each request, the first one
included, it asks the platform's module whether the URL may be
requested. The module refuses hosts that are not its platform's, and
recognizes a redirect to the login page, which becomes `login_required`
without fetching that page. Only a GET is redirected; to a POST, a
redirect is a failure.

### Hosts

Every request goes to a host of the platform it is for, over `https`. A
link with `http` is requested with `https`; a redirect to `http` is
refused. This holds for media as well, whose addresses come out of a
page and are no more trusted than the page is: a page that names an
address in the local network must not make the program connect to it.

### Limits

`client_options` sets them; these are the defaults.

| Limit | Default | Applies to |
|---|---|---|
| connect timeout | 15 s | each connection |
| page timeout | 30 s | each page, from request to last byte |
| stall timeout | 30 s | media: the longest time without a byte |
| page size | 16 MiB | a page, after decompression |
| media size | 1 GiB | each file |
| redirects | 8 | each request; not an option |

Media have no limit of total time, since a large file over a slow line
takes as long as it takes, but a transfer that stands still ends. A
server that announces a body over the limit is refused before the body
is read, and one that does not is cut off when it passes the limit.

### When a platform has had enough

The status 429 is `rate_limited`. If the answer says how long to wait, in
`Retry-After` or a header of the platform's own, the error has it as
`retry_after()`. The library does not wait and try again by itself: only the program knows what else it is asking the platform.

`client_options::request_interval` keeps requests for pages of a platform
apart. It is 0 by default: what the platforms accept is not known, and a
default would be a guess that slows down everybody who fetches one post.

### Request headers

Platforms decide by the request headers what they serve. A module
defines the headers its platform is asked with; by default they are
those that Chrome sends when a person opens a link, in its order: the client
hints (`sec-ch-ua` and two more), `Upgrade-Insecure-Requests`,
`User-Agent`, `Accept`, the `Sec-Fetch-*` headers and `Accept-Language`.
Without a browser's headers Instagram answers with a cropped thumbnail
instead of the post, and Facebook leaves out most of it
([decision](decisions/2026-12-23-browser-like-headers.md)). The client hints
make no difference today; they are there so that the headers do not contradict
each other ([decision](decisions/2026-12-28-client-hints.md)). Chrome's version
is named in one place, `kChromeVersion` in `platform/registry.cpp`, from which
the brands in `sec-ch-ua` are computed.

`client_options::user_agent` replaces all of them with that one
`User-Agent`, for a program that wants to be known by its own name. It
is not merely put in the place of the browser's: a browser's name
without a browser's other headers is refused by Facebook with status
400.

### The libcurl backend

`make_curl_http_client()` returns it. It keeps its connections open for
the next request to the same host, checks certificates and host names
always, accepts compressed bodies, and takes a proxy from the usual
environment variables, as libcurl does by default. `http` works in the
backend, for tests against a local server; the fetcher never asks for
it.

libcurl's global state is set up once per process, by the first
backend.

### The Asio backend

`make_http_client(http_backend::asio)` returns it when the library was built
with `LIBSOCIAL_ASIO`
([decision](decisions/2026-12-28-asio-backend.md)). It is made of three
parts in `src/libsocial/http/`:

- `asio_client.cpp`: connections, names, timeouts and TLS;
- `asio_answer.cpp`: HTTP/1.1, from bytes to a status, headers and a body;
- `asio_proxy.cpp`: which proxy the environment names.

**Timeouts.** Asio's operations are asynchronous. `send()` starts one, and
runs the `io_context` on the caller's thread until it is done or its time is
up. So the code reads from top to bottom, and no operation is without a
timeout, if the request has one. The time to connect covers looking up the
name (section 2, Threads), the proxy and TLS as well. The stall timeout is
for each piece that arrives, however small.

**Connecting.** The addresses of a host are tried in turn, IPv6 and IPv4 by
turns. The next one is started after 250 ms without an answer, beside those
before it, so that a network whose IPv6 leads nowhere costs a moment and not
the whole timeout.

**TLS** is OpenSSL's, at least version 1.2, with the certificates that
OpenSSL finds on the system. The certificate has to be for the host name or
IP address; a name only in its subject does not count. A connection that
ends without `close_notify` is cut off, unless the answer said how long it
is.

**Answers** are read strictly, since a server, or somebody between, may want
them to be read in two ways. These are errors: a length together with a
transfer encoding, two different lengths, a length that is no plain number,
any transfer encoding but `chunked`, lines that do not end in CR LF, and a
change of the protocol. Headers, trailers, interim answers and the
extensions of chunks may take 256 KiB together. The body is passed on in
pieces of at most 64 KiB, and uncompressed ones as they come out, so that the
sink can stop a bomb.

**Connections** are kept for the next request, four of them for up to a
minute. One is used again only if its last answer was read to its end and
nothing has come since. If the server closes one just when a request is on
its way, a GET is sent again over a new connection; a POST is not, since the
server may have acted on it.

**Proxies** come from the variables that curl reads, with the same meaning:
`http_proxy` in lower case only, `https_proxy`, `all_proxy` and `no_proxy`
in both. Only proxies that speak `http` are supported. Any other one is an
error: a request that went around it could show the address of the user to
somebody who should not see it.

What it does not do, and the libcurl backend does: HTTP/2, brotli and
zstd, proxies over TLS or SOCKS, and IPv6 addresses in a URL, which
libsocial does not take from a link either.

### The crnet backend

`http_backend::crnet`, in builds with `LIBSOCIAL_CRNET`
([development.md](../development.md), The crnet client). It makes its
requests with [crnet](https://github.com/ammarfaizi2/crnet), the network
stack of Chromium behind a C API, so that the TLS handshake, HTTP/2 and
HTTP/3 are those of Chrome. Why it is built as it is, is in a
[decision](decisions/2026-12-28-crnet-backend.md).

**Headers.** The caller's are sent, in their order. The stack adds what
the protocol needs, `Accept-Encoding`, and in HTTP/2 and HTTP/3 `priority`,
and none of the headers that crnet can fill in for a browser. One thing
is changed: a `User-Agent` that says it is Chrome gets the version of
the Chrome that crnet is made of, and so does its `sec-ch-ua`, since
another version would contradict the handshake.

| `client_options::user_agent` | What the platform sees |
|---|---|
| not set | the headers of the platform's module, with crnet's version of Chrome, and that Chrome's handshake |
| a program's own name | that name alone, and still Chrome's handshake, which contradicts it: libcurl's backend is the better one for this |
| a `User-Agent` of Chrome | that one with crnet's version, and the handshake that belongs to it |

With the modules' headers it is all that Chrome sends, in its order, but for
`Accept`, which does not ask for AVIF, WebP and the like, and for
`Accept-Encoding` and `priority`, which the stack adds at the end.

**What Chromium would do by itself.** Its cookies, redirects and cache are
off, and an answer that asks for a login is passed on like any other.
Beyond that:

- A certificate can name an address where to fetch another one that the
  server left out, and Chromium does that before it trusts any of them.
  Whoever answers in place of a server could so make the program ask any
  address, those of its own network included, and past a proxy. These
  requests are led to a proxy that does not exist. A server that leaves
  out a certificate fails with `tls_failed`, as with libcurl.
- `http` becomes `https` where Chromium knows that a host wants it, from
  a list, an earlier answer or the DNS, by a redirect that no server
  sent. It is not passed on as an answer, but fails with
  `network_failed`. The fetcher never asks for `http`.
- HTTP/3 is used where a server offers it, in the DNS or with `Alt-Svc`,
  as Chrome does, and never through a proxy. `Alt-Svc` may name another
  address than the host's. The server there has to have the host's
  certificate.
- A request on a kept connection that turns out to be closed is sent once
  more on a new one, as libcurl does.

**Differences to libcurl's backend.** Certificates are checked against
the Chrome Root Store inside `libcrnet.so`, and against roots that the
user added to the NSS database in their home directory, not against the
system's: a root that a company has installed in the system is not known.
The body of a redirect is not passed on. Ports that Chromium holds to be
unsafe, such as 25, are refused.

**Proxies** come from the same environment variables, read for each
request, with `no_proxy` as current versions of curl read it. A SOCKS5
proxy always gets the name of the host and looks it up itself, also with
`socks5://`. What crnet cannot do fails with `network_failed`, without
any connection: `socks4a://`, a user name for SOCKS4, and port 80 for
other proxies than `http://` ones, which crnet 0.36 mistakes for the
default port.

**Threads and processes.** crnet has a thread for each client and some
for the process, which run until it ends. They block all signals, so
that the program's handlers run on its own threads. The sink is called
on the thread that called `send()`, which takes the body from a buffer
of 1 MiB; when that is full, the stack stops reading from the network.
After a `fork()` the child has none of these threads. There, `send()`
fails with `internal`, and `make_http_client()` returns `nullptr`; a child
that starts another program is not concerned.

**What it leaves in the process.** The first client loads `libcrnet.so`
with `dlopen()`, and it stays loaded. The NSS library in it sets
`SIGPIPE` to be ignored in the whole process and makes a database in the
user's home directory, `~/.local/share/pki/nssdb`, if there is none.
