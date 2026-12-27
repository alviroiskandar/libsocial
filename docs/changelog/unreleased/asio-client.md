# asio-client

The library can be built with a second HTTP client, made with C++ Asio and
OpenSSL: the option `LIBSOCIAL_ASIO`, which is off by default. A program
picks it with `make_http_client(http_backend::asio)`, in C
`libsocial_client_set_http_backend()`.
