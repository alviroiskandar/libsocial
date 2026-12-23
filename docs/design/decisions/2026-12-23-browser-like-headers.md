# Decision log: 2026-12-23, requests look like a browser's by default

The platforms choose what they serve by the request's headers. Measured
on 2026-12-23, without a login, on one public post each:

| Headers | Facebook | Instagram |
|---|---|---|
| a browser's `User-Agent`, `Accept*` and `Sec-Fetch-*` | the post's data in 16 of 28 pages, else a link preview | the post's data in all of 9 pages |
| `libsocial/0.1` or curl's own `User-Agent`, nothing else | the link preview in all of 3 pages | the link preview in all of 3 pages: a 640x640 crop of the first of four photos |
| `Mozilla/5.0` and one `Sec-Fetch-*` header | the link preview in both of 2 pages | not tried |
| a browser's `User-Agent` alone | status 400 | not tried |

So by default a module sends what a browser sends when a person opens
the link. Otherwise the main use of the library, saving a post whole,
would not work on Instagram and be incomplete on Facebook.

The other side of it: a platform's operator sees a browser where there
is a program. For programs that want to be recognized,
`client_options::user_agent` replaces the whole set by one honest
header, and the documentation says what that costs. libsocial goes no
further in looking like a browser: it runs no scripts, stores no
cookies and does not imitate a browser's TLS handshake.
