# platform-x

Fetch posts from X, formerly Twitter.

## Why

It is one of the four platforms libsocial is meant for.

## Scope

- Links on `x.com` and `twitter.com`, `/<user>/status/<id>` and
  `/i/status/<id>`.
- Text, photos and videos of a public post.
- `docs/platforms/x.md`.

## Design notes

- What X serves without a login has not been measured. Candidates are
  the page itself, the interface behind X's own embedded posts, and a
  guest token, in this order: the first needs nothing, the last a
  request before the request.
- The steps are in design.md section 5, Adding a platform.

## Depends on

- `client-core`

## Done when

- A post with a text and photos is saved whole, by each form of link.
