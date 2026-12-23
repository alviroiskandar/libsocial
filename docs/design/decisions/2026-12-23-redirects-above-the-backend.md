# Decision log: 2026-12-23, redirects are followed above the backend

libcurl can follow redirects itself. libsocial does not use that: a
backend makes a single exchange, and the fetcher above it follows
redirects.

- Every hop has to be checked against the platform's hosts, or a
  redirect could lead anywhere, the local network included. libcurl can
  limit the protocols of redirects, not their hosts.
- A redirect to a login page is an answer in itself. Seen before it is
  followed, it saves fetching a page of several hundred kilobytes.
- The rules hold for every backend a program brings, are written once,
  and are tested without a network.

The price is a loop of some fifty lines and the resolving of relative
`Location` headers.
