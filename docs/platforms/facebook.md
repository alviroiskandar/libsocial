# Facebook

Public posts with a text and any number of photos are fetched whole. A
post with a video, a shared post or another kind of attachment comes back
incomplete, with the text and what could be read.

## Links

`<id>` is a number; where marked, it can also be a `pfbid...` code,
which Facebook uses in addresses today.

| Link | Names |
|---|---|
| `/<owner>/posts/<id>` (also pfbid) | the post, or a photo in it |
| `/<owner>/posts/<title>/<id>` | the same |
| `/<owner>/photos/<id>`, `/<owner>/photos/<album>/<id>` | a photo |
| `/photo/?fbid=<id>`, `/photo.php?fbid=<id>` | a photo |
| `/<id>` | a photo, or a post |
| `/permalink.php?story_fbid=<id>&id=<owner>` (also pfbid) | a post |
| `/story.php?story_fbid=<id>&id=<owner>` (also pfbid) | a post |

`<owner>` is a user name or a numeric ID. Hosts are `facebook.com` with
`www`, `m`, `web` or `mbasic` before it, and `fb.com` with `www` or `m`.
Other hosts below `facebook.com` do not show posts.

A photo has an ID of its own, which differs from that of its post by
little. Links with either lead to the same post, and `post.id` is always
the post's.

Every link with an owner is requested as
`https://www.facebook.com/<owner>/posts/<id>`, which works with the
number of the post, that of its photo, and the pfbid code. A wrong owner
does not work.

## Access

Without a login, `/<owner>/posts/<id>` is the only address that shows a
post. The others redirect to `/login/`, on the mobile hosts as well.

For a link without an owner, the module asks the page that shows a post
in other web sites:

    /plugins/post.php?href=<https://www.facebook.com/photo.php?fbid=ID>&show_text=true

Its links with the parameter `ref=embed_post` lead to the permalink, and
its `abbr` element has the time in `data-utime`. It answers only when
`href` has the form of a photo's address, and only for a photo's ID. The
bare ID of a post therefore ends in `login_required`.

Request headers: with a browser's `User-Agent` alone Facebook answers
with status 400; it wants the `Sec-Fetch-*` headers with it. With another
`User-Agent`, such as a program's own, every page came without the
post's data (see Pages), so posts are incomplete then.

## Pages

The permalink's page comes in two variants. Which one comes varies from
request to request, also on one connection.

- **With the post's data**, about 820 KB. A `script` element of the type
  `application/json` has an object with the post's number in `post_id`,
  `creation_time`, `attachments` and
  `comet_sections.content.story`, which in turn has `message.text` and
  `actors`. A photo is an attachment whose `styles.attachment.media` has
  the type `Photo`, with `photo_image.uri`, the original size in
  `viewer_image`, and `accessibility_caption`.
- **With a preview only**, about 375 KB: the tags `og:url`, `og:title`
  (the author's name), `og:description` (the text) and `og:image`. It
  names one photo at most and no time, and whether a long text is
  shortened has not been checked.

A post with several photos has one attachment, whose
`styles.attachment` lists them in `all_subattachments`: up to five in
`nodes`, and how many there are in `count`. For a single photo the list
is there and empty. When it is cut, the module asks for the album's page,

    /media/set/?set=<mediaset_token>

which is served without a login. Its JSON has an object with all photos
in `media.edges`, in the same order; the module knows the right object by
the photos that it has already. Those that only this page lists come
without a description. If the page does not come, or has fewer photos than
`count`, the post is incomplete and says how many it lacks.

`og:url` is in both and has the post's number, which the module then
looks for. Look-alikes in the JSON: posts of other people, suggested
below (`related_discussions_stories`), have the same form with another
`post_id`; comments carry the same `post_id`, without the rest. `og:type`
says `video.other` for a post with a photo, and means nothing.

The module asks up to four times, with `retry_delay` in between, until
the page has the data, and falls back to the preview.

## Media

Photos are JPEG files on hosts below `fbcdn.net`. Their addresses are
signed, except for the parameter `ctp`, which has the size to scale down
to (`s640x640`). Without it the photo comes in the size that
`viewer_image` says, which is also in `cstp` (`mx2048x1365`). Leaving out
`stp` or `cstp` ends in status 403.

The files carry no EXIF data, only a mark of Facebook's own. The preview
of a post without a photo shows the author's picture; its path has a
directory that ends in `-1`, photos have `-6`.

## Missing posts

A post that is deleted, private or was never there has status 200 and a
page without `og:` tags: `unavailable`. The three cases cannot be told
apart. The page for embedding says that the post is no longer available,
which becomes `login_required`, since a bare ID may belong to a post that
is there.

## Rate limits

Not known. Some 80 requests in an hour were answered.

## Not supported

- videos and reels, `fb.watch`: `facebook-video`
- `/share/...` and posts in groups: `facebook-share-links`
- posts behind a login: `cookies-login`

## Measurements

On 2026-12-23, without a login, from an address of a data center, with
one post that has a text and a photo. The variant with the data came in
16 of 28 requests with a browser's headers and in none of 5 without. Posts with 2,
4 and 10 photos were added the same day; the album's page came with its
list in 6 of 6 requests, for albums of 1, 2 and 10. No album that needs a
second page was seen. Attachments of other kinds have not been seen; the
module recognizes them by what they lack.
