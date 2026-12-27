# crnet-client

An HTTP client made with crnet, the network stack of Chromium, for
requests that look like Chrome's down to the TLS handshake. It is an
option of the build, `LIBSOCIAL_CRNET`, and off by default. A program
chooses it with `make_http_client(http_backend::crnet)`, in C with
`libsocial_client_set_http_backend()`.
