# instagram-photo-posts

Fetch public Instagram posts with a text and one or more photos.

## Why

It is the second platform, and shows that the design is not made for
one.

## Scope

- Links: `/p/<code>/`, `/<user>/p/<code>/`, `/reel/<code>/`,
  `/reels/<code>/` and `/tv/<code>/`.
- Every photo of a post, in full size and in order; text, author, time.
- `docs/platforms/instagram.md`.

## Design notes

- The page's JSON also has the user's latest posts, among them a short
  copy of the same post with the same code.
- Without a browser's headers the page has only a cropped thumbnail.

## Depends on

- `client-core`

## Done when

- A post with several photos is saved whole.
- Fixtures cover a post with one photo, one with several, the short copy
  and a missing post.
