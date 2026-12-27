# 3. The public API

### C++

`<libsocial/libsocial.hpp>`, namespace `libsocial`:

```cpp
libsocial::client c;
libsocial::post p;

if (libsocial::error e = c.fetch(link, &p))
	return report(e);	/* e.code(), e.message() */
if (libsocial::error e = c.save(p, "downloads"))
	return report(e);
```

- `client` fetches and saves posts. `client_options` sets its limits,
  the identity it shows (section 4, Request headers) and the HTTP
  client it uses.
- `post` holds the platform, the post's ID and address, its author,
  title, text and time, its media, and whether it is complete. It is a plain
  struct.
- `platform_of(link)` tells which platform a link belongs to, without a
  request, for a program that looks for links it can handle.
- Functions return an `error`, which is true when it holds a failure.
  The library throws nothing of its own; running out of memory throws
  `std::bad_alloc`, as in any C++ code.

### C

`<libsocial/libsocial.h>` offers the same to C, with every name
prefixed `libsocial_`. Clients, posts and lists of saved files are
opaque: a program gets a pointer, reads through accessors and frees it.
Functions that can fail return 0 or a `LIBSOCIAL_ERR_*` code, and
`libsocial_client_error()` has the message of the client's last
failure.

The C API is a thin layer: it converts arguments, calls the C++ API and
keeps the message. No exception passes through it. Each function has a
manual page in `man/`, which `make check-man` checks.

### Complete and incomplete posts

A platform may serve only a part of a post: Facebook sends some
requests a page without the post's data, only with the tags that
describe a link preview. A preview shows one photo of several, perhaps
a shortened text, and does not say so.

`post.complete` is false when libsocial knows or must assume that
something is left out, and `post.missing` says what. The rule for the
modules is that doubt means incomplete: a post is complete only when
the platform's own data on it was read, and every part of it was
understood. When what is left would mislead more than it helps, such as
a cropped thumbnail, the call fails instead.

### Posts that share another one

`post.shared` is the other post, with an author, a text, a time and media
of its own. Nothing of it is in the fields of the post that shares it: a
program that shows the text under the author's name must not put words
into someone's mouth.

A post is complete only if the one it shares is. A module that cannot read
the other one leaves `shared` empty and the post incomplete; so do all but
Facebook's today. One level is read: what the shared post shares in turn is
missing.

### Errors

An error has a code, for the program to act on, and a message, for
people. The codes tell apart what a program can do about them:

| Code | Meaning |
|---|---|
| `invalid_argument` | a call that makes no sense, such as saving an empty post |
| `invalid_url` | the link is not an `http` or `https` URL |
| `unsupported_url` | no platform takes it, or it is not a post's |
| `login_required` | the platform asks for a login: always, or for a while |
| `unavailable` | the platform says there is no such post, or not for everyone |
| `layout_changed` | the page came, but not as libsocial knows it |
| `rate_limited` | the platform asks to slow down |
| `http_status` | another HTTP status than expected |
| `refused_host` | a redirect or a media address leads away from the platform |
| `network_failed` | no connection, or it broke |
| `tls_failed` | no secure connection, for example because of the server's certificate |
| `timed_out` | a limit of time was reached |
| `too_large` | a limit of size was reached |
| `already_exists` | saving would overwrite a file |
| `io_failed` | the file system refused |
| `out_of_memory` | only from the C API |
| `internal` | a bug in libsocial |
| `program_missing` | another program that the call needs cannot be started (section 10) |
| `program_failed` | that program failed, for a reason that is none of the above |

`login_required` is no proof that a post is not public. A platform may
send an address that has asked for much to its login page, and that looks
the same. A program should not note a post as private because of one such
answer; if public posts fail with it too, it is the address.

`layout_changed` is the one that means libsocial needs an update. It is
kept apart from `unavailable` so that a program does not report a post
as deleted when the platform merely changed its pages.

### Versions and the ABI

Versions are `MAJOR.MINOR.PATCH`. The C API is the stable one: within a
major version, functions are added but never changed or removed, enum
values keep their numbers, and structs stay opaque.

The C++ API passes `std::string` and `std::vector`, so a program has to
be built with a compatible compiler and standard library, and a new
field in `post` changes its layout. Programs in C++ are therefore
rebuilt for each new `SONAME`. Until 1.0, a new minor version may
change both APIs.

Only what the public headers declare is exported; everything else is
hidden, simdjson included.
