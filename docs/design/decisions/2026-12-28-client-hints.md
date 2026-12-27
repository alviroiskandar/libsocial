# Decision log: 2026-12-28, Chrome's client hints

Requests say in `User-Agent` that they come from Chrome, but left out what
Chrome sends with it: its client hints (`sec-ch-ua`, `sec-ch-ua-mobile`,
`sec-ch-ua-platform`), `Upgrade-Insecure-Requests` and `Sec-Fetch-User`. Now they
have all of them, in Chrome's order.

Whether it makes a difference was measured before, on 2026-12-28, without a
login, from an address of a data center. Requests with and without them took
turns, and what counts is whether a page had the post's data:

| Platform | libcurl, without | libcurl, with | crnet, without | crnet, with |
|---|---|---|---|---|
| Facebook, two posts | 16 of 16 | 16 of 16 | 16 of 16 | 16 of 16 |
| Instagram, two posts | 6 of 6 | 6 of 6 | 6 of 6 | 6 of 6 |
| Threads, two posts | 6 of 6 | 6 of 6 | 6 of 6 | 6 of 6 |

Seven posts of these platforms and of X gave the same 29 files before and after,
with each of the three HTTP clients.

- **No platform reacts to them today**, neither better nor worse. They are sent
  because a browser never leaves them out: headers that contradict each other
  are the easiest sign of a program, and the first platform to look at them
  would refuse all requests at once.
- **The brands are computed, not written down.** Chrome puts a brand that does
  not exist into the list, whose name, version and place follow from its own
  version by a rule in Chromium's source. A copied line would be forgotten when
  the version is raised, and contradict it from then on.
- **`Accept` stays shorter than Chrome's.** Chrome also asks for AVIF, WebP and
  JPEG XL. The same headers are sent for photos, and a server could answer with
  another file than the one that was uploaded.
- **Not for programs that name themselves.** `client_options::user_agent`
  replaces these headers as it did the others.
