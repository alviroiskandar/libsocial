# facebook-multi-photo

Fetch all photos of a Facebook post that has several.

## Why

Such a post comes back incomplete, with the photos that the module
recognizes.

## Scope

- How the page's JSON lists the photos, and whether it lists all of them
  when there are many: the page shows about five and a count.
- If it does not, where the rest can be found without a login.
- The order of the photos, and their own captions, if they have any.

## Design notes

- The attachment has a list `all_subattachments` with `nodes`, which is
  empty in a post with a single photo.

## Depends on

- `facebook-photo-posts`

## Done when

- Posts with two, five and more than five photos are fetched whole, or
  the post says how many are missing.
