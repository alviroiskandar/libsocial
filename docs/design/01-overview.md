# 1. Overview

libsocial is a library that downloads the content of a social media
post. Given a link to the post, it returns the post's text, author,
time and media, and saves them to a directory.

It is written in C++17, built with CMake as a shared library
(`libsocial.so`), and used through a C++ API or a C API. It
knows Facebook, Instagram, Threads and X, and with the help of yt-dlp
YouTube.

### Goals

- One call from a link to the post, whichever of the platform's URL
  forms the link has.
- The text and the media of a post, in the best quality the platform
  serves without a login.
- Media kept byte for byte as served, with the post's metadata in a
  file beside them.
- A post that could not be read whole is never passed off as whole: the
  call fails with an error that says why, or returns the post marked
  incomplete with what is missing.
- A new platform is a directory of its own and one row in a table. The
  code that all platforms share does not know any of them.
- The HTTP client can be replaced by the program that uses the library.

### Non-goals for now

- Crawling. One call fetches one post; there is no listing of profiles,
  groups or tags, and no following of links from one post to others.
- Logging in, and posts that only logged in or invited people may see.
- Publishing, commenting and reacting.
- A command line tool. `examples/` holds small programs that show the
  APIs.
- Systems other than POSIX ones.

### What the platforms allow

Facebook's `robots.txt` says that collecting data through automated
means is prohibited without Meta's express written permission, and that
of X disallows all pages to programs.
libsocial does not have such a permission and cannot give one: whoever
runs a program that uses it is responsible for having the right to
download a post, and may find their address or account blocked. This is
one reason why libsocial fetches single posts on request and does not
crawl, and the README says so where a new user reads it first.
