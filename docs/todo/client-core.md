# client-core

The C++ API without a platform: the types, the errors, the client, the
interface of the modules and their table.

## Why

It is what the platform modules plug into and what programs see.

## Scope

- `<libsocial/libsocial.hpp>`: `client`, `client_options`, `post` and
  its parts, `platform_of()`; `<libsocial/error.hpp>`.
- `platform_module` and the table (design.md section 5, The module).
- `client.fetch()`: parse the link, find the module, call it.

## Depends on

- `http-client`

## Done when

- Links that are no URLs, or no platform's, fail with their own errors
  and without a request.
- `docs/api.md` describes the C++ API.
