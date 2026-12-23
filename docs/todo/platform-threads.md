# platform-threads

Fetch posts from Threads.

## Why

It is one of the four platforms libsocial is meant for.

## Scope

- Links on `threads.net` and `threads.com`, `/@<user>/post/<code>`.
- Text, photos and videos of a public post.
- `docs/platforms/threads.md`.

## Design notes

- Threads is run by the makers of Instagram, and may share the form of
  its media objects and codes. The code for them should be shared only
  once that is seen, not before.
- The steps are in design.md section 5, Adding a platform.

## Depends on

- `instagram-photo-posts`

## Done when

- A post with a text and photos is saved whole, by each form of link.
