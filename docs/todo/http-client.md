# http-client

The replaceable HTTP client: its interface, the libcurl backend and the
fetcher that applies the rules for redirects, hosts and limits.

## Why

Every platform needs it, and the rules of what may be requested must
hold in one place for all of them.

## Scope

- `<libsocial/http.hpp>` as in design.md section 4, The client
  interface.
- The libcurl backend, with connections kept for reuse.
- The fetcher: redirects, checks of each URL, size and time limits,
  statuses turned into errors.
- Tests of the fetcher on a client that answers from memory, and of the
  backend against a server on the loopback interface.

## Design notes

- libcurl 7.81 has neither `CURLOPT_PROTOCOLS_STR` (7.85) nor a
  thread-safe `curl_global_init()` (7.84).

## Depends on

- `project-skeleton`
- `parsing-helpers`

## Done when

- The tests cover redirects, refused hosts, both limits of size, the
  timeouts, a broken transfer and a certificate that is not trusted.
