# facebook-photo-posts

Fetch public Facebook posts with a text and a photo.

## Why

It is the first platform, and proves the design.

## Scope

- Links: `/<owner>/posts/<id>`, `/<owner>/posts/<title>/<id>`,
  `/<owner>/photos/...`, `/<id>`, `/photo/?fbid=<id>`, `/photo.php`,
  `/permalink.php` and `/story.php`, on `facebook.com`, its mobile hosts
  and `fb.com`, with numeric and `pfbid` IDs.
- Both variants of the page (design.md section 5, Facebook).
- The photo in full size, the text, the author, the time.
- `docs/platforms/facebook.md`.

## Design notes

- The ID in a photo's link is the photo's, not the post's.
- The photo's address has a parameter with the size to scale to that is
  not covered by its signature: without it the full size comes.

## Depends on

- `client-core`

## Done when

- All forms of links to one post give the same post.
- Fixtures cover both variants, the page for embedding, a missing post,
  and a page where other people's posts come first.
