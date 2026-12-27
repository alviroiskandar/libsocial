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
those a browser sends when a person opens a link: a browser's
`User-Agent`, `Accept`, `Accept-Language` and the `Sec-Fetch-*` headers.
Without them Instagram answers with a cropped thumbnail instead of the
post, and Facebook leaves out most of it
([decision](decisions/2026-12-23-browser-like-headers.md)).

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
