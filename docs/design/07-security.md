# 7. Security and limits

### Untrusted input

Links come from users, and pages and media from servers; none of them
is trusted.

- **Links** are parsed strictly. A URL with a user name, a control
  character, a space or a backslash is refused, since parsers disagree
  about what its host is.
- **Hosts** are checked before every request, redirects and media
  included (section 4, Hosts), so neither a link nor a page can make a
  program connect to an address of an attacker's choice.
- **Sizes and times** are bounded (section 4, Limits).
- **Pages** are read by code written for hostile input: simdjson, with
  a bound on nesting, and the HTML scanner, which reads through a
  bounds-checked view. Their tests run under AddressSanitizer and
  UndefinedBehaviorSanitizer.
- **File names** are built from a checked ID and a counter (section 6,
  Files and names), and existing files are not replaced.
- **Other programs** are run only if the calling program allows it, without a
  shell, and with nothing of a link but the checked ID (section 10). What
  yt-dlp does by itself is out of the library's hands: the hosts it asks are
  not checked.

Certificates are always checked. There is no option to turn that off.

### What a request tells the platform

A request shows the platform the address of the machine and the post
that was asked for. libsocial sends no cookies, no referrer and nothing
that identifies the program or its user, unless the program sets a
`User-Agent` of its own. X hands out a token that a client shows with its
requests for as long as it lives, which tells X that they come from one
visitor.

By default the headers are a browser's (section 4, Request headers).
The platforms can still tell that no browser is there: no scripts run,
and the TLS handshake is libcurl's, unless the program chose the crnet
backend (section 4, The crnet backend). libsocial does not try to hide
that.

A module may pass a check that a platform puts before programs, as yt-dlp
does with YouTube's scripts
([decision](decisions/2026-12-28-passing-checks.md)). What it cannot pass is
reported as it is: a login page or a request to slow down makes the call fail
and say so, because only the program can know what to do about that. The only
requests repeated are those of section 5, Facebook, a few and with a pause
between them, one with a new token when X says that the old one has expired,
and one for a video on YouTube whose addresses have expired.
