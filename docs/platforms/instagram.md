# Instagram

Public posts are fetched whole: the text, one or more photos in full
size, and videos, reels included, with sound. Videos are at most 720 pixels wide unless the program asks for
larger ones (see Media).

## Links

| Link | |
|---|---|
| `/p/<code>/` | any post |
| `/<user>/p/<code>/`, `/<user>/reel/<code>/` | any post |
| `/reel/<code>/`, `/tv/<code>/` | any post, whatever its kind |
| `/reels/<code>/` | a feed that begins with that video |

Hosts are `instagram.com` with or without `www` or `m`, and `instagr.am`.
A code consists of letters, digits, `-` and `_`, and may end in `-`. It
is the post's ID here, `post.id`.

Every form is requested as `https://www.instagram.com/p/<code>/`.
`/reels/` must not be requested: its page has videos of other people as
well, new ones each time.

## Access

Public posts are shown without a login to requests with a browser's
headers. A program's own `User-Agent` gets a page with the tags of a link
preview, whose image is a crop of 640 by 640 pixels of the first photo.
libsocial does not return that: the call fails with `layout_changed`.

## Pages

The page has its data in `script` elements of the type
`application/json`. The post is the object at
`xig_polaris_media.if_not_gated_logged_out`, whose neighbor `code` is the
code that was asked for:

| Field | |
|---|---|
| `user` | `pk`, `username`, `full_name` of the author |
| `caption.text` | the text; `caption` is null without one |
| `taken_at` | the time; `caption.created_at` is that of the last edit |
| `media_type` | 1 photo, 2 video, 8 several |
| `carousel_media` | the items of several, each with a `media_type` |

A look-alike: `user.polaris_ordered_timeline_connection` lists the
author's latest posts, among them perhaps the same post with the same
code, but without its media.

An object with several items repeats the image of the first one, and a
video has images too, for its cover. Neither is one more photo.

## Media

Files are on hosts below `cdninstagram.com`; hosts below `fbcdn.net` are
accepted as well, though none was seen.

**Photos**: `image_versions2.candidates[0].url` is the photo in the size
of `original_width` and `original_height`. Paths end in `.heic`, and the
files are JPEG. The later candidates are smaller, or cropped.

**Videos**: `video_versions[0].url` is an MP4 file with picture and
sound. It is at most 720 pixels wide, though three of four videos were
uploaded in 1080. In that size Instagram has only separate files for the
picture and the sound, which `video_dash_manifest` names. They are taken
with `client_options::largest_video`, and joined. The size of the original
is not the file's, so width and height are not given. A video without
sound may have lost its music to its license; Instagram has it no other
way.

Addresses are signed, no parameter can be changed, and they expire after
four days for photos and one and a half for videos.

## Missing posts

A post that is not there has status 200 and a page whose
`initialRouteInfo.route.tracePolicy` is `polaris.httpErrorPage`:
`unavailable`. That word occurs elsewhere in every page. When
`if_not_gated_logged_out` is null, the post is taken to be shown only to
some, `login_required`; no such post was seen.

## Rate limits

Not known. 45 pages in five minutes were answered.

## Not supported

- stories, profiles and tags, which are not posts

## Measurements

On 2026-12-23, without a login, from an address of a data center: 40
requests for 9 posts with a browser's headers, all of which had the data,
and 5 with others, none of which had. No post was found that mixes photos
and videos; that its items look like single ones is an assumption.
