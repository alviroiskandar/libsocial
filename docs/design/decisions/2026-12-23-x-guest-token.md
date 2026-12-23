# Decision log: 2026-12-23, X is asked with a guest token

X's page of a post has nothing in it, not even the tags of a link
preview. What was found, without a login:

| Way | Gives | Lacks |
|---|---|---|
| the page | nothing | everything |
| `publish.x.com/oembed`, for embedding | text, author, day | photos, videos, the time, the rest of long texts |
| the query of X's embedded posts | photos and videos | the rest of long texts; it refused every request of a program |
| the query of X's own page, with a guest token | everything | - |

libsocial uses the last one. It is what X's page does for every visitor:
a POST gets a token, and a GET with the token the post.

- The key that the first request needs is in the scripts of X's page and
  the same for everybody. It identifies that page, not a person, and was
  not given to libsocial. X can end this at any time.
- The query's name and its switches belong to one version of the page. A
  change ends in `layout_changed`. Reading them from the scripts at run
  time would take several large downloads and break as easily.
- The query for embedded posts wants parameters that obfuscated code
  computes. That is a lock, and libsocial does not pick it. The same
  holds if X should start to demand such a value here.
- X's `robots.txt` disallows all of this to programs, which the README
  says (section 1, What the platforms allow).
