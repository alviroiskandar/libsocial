# Facebook

Public posts with a text and any number of photos and videos, reels
included, are fetched whole. Videos come with sound, but not always in
the size they were uploaded in (see Media). A post that shares another
one comes with the other as `post.shared`. One with another kind of
attachment comes back incomplete, with the text and what could be read.

## Links

`<id>` is a number; where marked, it can also be a `pfbid...` code,
which Facebook uses in addresses today.

| Link | Names |
|---|---|
| `/<owner>/posts/<id>` (also pfbid) | the post, or a photo in it |
| `/<owner>/posts/<title>/<id>` | the same |
| `/<owner>/photos/<id>`, `/<owner>/photos/<album>/<id>` | a photo |
| `/photo/?fbid=<id>`, `/photo.php?fbid=<id>` | a photo |
| `/<id>` | a photo, a video, or a post |
| `/groups/<group>/posts/<id>`, `/groups/<group>/permalink/<id>` | a post in a group |
| `/groups/<group>/?multi_permalinks=<id>` | the same |
| `/share/<code>/`, `/share/p/<code>/`, `/share/r/<code>/`, `/share/v/<code>/` | any of the above and below, or something else |
| `/reel/<id>`, `/watch/?v=<id>`, `/video.php?v=<id>` | a video |
| `https://fb.watch/<code>/` | a video |
| `/<owner>/videos/<id>`, `/<owner>/videos/<title>/<id>` | a video |
| `/permalink.php?story_fbid=<id>&id=<owner>` (also pfbid) | a post |
| `/story.php?story_fbid=<id>&id=<owner>` (also pfbid) | a post |

`<owner>` is a user name or a numeric ID, and so is `<group>`. Hosts are `facebook.com` with
`www`, `m`, `web` or `mbasic` before it, and `fb.com` with `www` or `m`.
Other hosts below `facebook.com` do not show posts.

A photo has an ID of its own, which differs from that of its post by
little. Links with either lead to the same post, and `post.id` is always
the post's. For a video it is the video's: Facebook has another number
for its post, but uses that of the video in the address.

A video is requested as `https://www.facebook.com/reel/<id>`, whether it
is a reel or not, which needs no owner. `/<owner>/posts/<id>` works for
videos too: the page's `og:url` is that of a video then, and the module
goes on to the page above.

The links of the share button have a code of their own. Facebook answers
with a redirect to one of the other forms, also to `/story.php`, which
wants a login. The module takes the address out of the redirect without
following it. For a code that does not exist the page asks for a login
(`login_required`), and one that leads to a profile is
`unsupported_url`.

The short links that videos used to have, on `fb.watch`, have a code as
well. That host redirects all of them to a login page, which redirects to
itself without end. The page that shows a video in other web sites knows
them:

    /plugins/video.php?href=<https://fb.watch/CODE/>&show_text=true

Its button for sharing, `/sharer/sharer.php` with `ref=embed_video`, has
the address of the video in `u`. Other links on the page do not do: those
in the video's text have the same `ref`. For a code that it does not know,
or a video that is gone, the page shows a notice and has no `video_id`
(`unavailable`).

A post in a public group is requested as
`https://www.facebook.com/groups/<group>/posts/<id>`. The form with
`multi_permalinks`, which the app makes, asks for a login itself.

Every other link with an owner is requested as
`https://www.facebook.com/<owner>/posts/<id>`, which works with the
number of the post, that of its photo, and the pfbid code. A wrong owner
does not work.

## Access

Without a login, `/<owner>/posts/<id>`, its like for groups and the pages
of videos are the only addresses that show a post. The others redirect to `/login/`, on the mobile hosts as well.

For a link without an owner, the module asks the page that shows a post
in other web sites:

    /plugins/post.php?href=<https://www.facebook.com/photo.php?fbid=ID>&show_text=true

Its links with the parameter `ref=embed_post` lead to the permalink, and
its `abbr` element has the time in `data-utime`. It answers only when
`href` has the form of a photo's address, and only for a photo's ID. When it does not, the module tries the ID as a
video's. The bare ID of a post therefore ends in `login_required`.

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
  shortened has not been checked. When the post shares another one, the
  photo is the other's, and so is the text unless the post has one of its
  own. Nothing in the preview says so, and `post.missing` warns of it.

A post with several photos has one attachment, whose
`styles.attachment` lists them in `all_subattachments`: up to five in
`nodes`, and how many there are in `count`. For a single photo the list
is there and empty. When it is cut, the module asks for the album's page,

    /media/set/?set=<mediaset_token>

which is served without a login. Its JSON has an object with all photos
in `media.edges`, in the same order; the module knows the right object by
the photos that it has already. Those that only this page lists come
without a description. If the page does not come, or has fewer than `count`, the post is incomplete and says how many it lacks.

The lists have videos too, of the type `Video`. In that of the post's page
a video brings its files, in
`video_grid_renderer.video.videoDeliveryLegacyFields`; as the only
attachment it has them in `videoDeliveryLegacyFields`. The album's page
names a video without its files, which the module then gets from the
video's own page.

In a group, `og:title` is the text once more and not the author's name.
The author has a number or a `pfbid` code for an ID, and no address: `url`
is null. With `client_options::find_username` the module asks for
`/profile.php?id=<author>`, which redirects to `/<user name>/` without a
login, and does not follow it. Some profiles do not redirect, and one
without a user name leads to `/people/<name>/<id>/`. Then the name stays
unknown, and the post counts as complete.

A post that shares another one has the other in
`comet_sections.content.story.attached_story`: `post_id`, `actors`,
`message` and `attachments` in the forms above, and the address in
`wwwURL`. Its time is elsewhere, below the outer `attached_story`, in the
`metadata` of its header. Its `attachments` belong to it alone; those of
the post that shares are empty. If the other post shares one in turn, both
are incomplete.

A link to a page elsewhere is an attachment with media of the type
`GenericAttachmentMedia`. Its address is in
`story_attachment_link_renderer.attachment.web_link.url`, its title in
`title_with_entities.text`; both go into `post.links`, since the text need
not have the address. Its picture is on a host that begins with
`external`, belongs to the other page and is left out. In the preview,
`og:image` can be that picture.

`og:url` is in both and has the post's number, which the module then
looks for. Look-alikes in the JSON: posts of other people, suggested
below (`related_discussions_stories`), have the same form with another
`post_id`; comments carry the same `post_id`, without the rest. `og:type`
says `video.other` for a post with a photo, and means nothing.

The module asks up to six times, with `retry_delay` in between, until
the page has the data, and falls back to the preview.

The page of a video, `/reel/<id>`, came with its data every time. The
video is an object with its number in `id` and a `creation_story`, which
has `creation_time`, `message.text` and `short_form_video_context` with
the `video_owner` and the `playback_video`. The page goes on to other
videos, whose files can come first, so the number has to be right both at
the object and at the player.

## Media

Photos are JPEG files on hosts below `fbcdn.net`. Their addresses are
signed, except for the parameter `ctp`, which has the size to scale down
to (`s640x640`). Without it the photo comes in the size that
`viewer_image` says, which is also in `cstp` (`mx2048x1365`). Leaving out
`stp` or `cstp` ends in status 403.

**Videos** are MP4 files with picture and sound, in
`playback_video.videoDeliveryLegacyFields`: `browser_native_hd_url`, and
`browser_native_sd_url` for a smaller one. `width` and `height` of the
player are those of the original: a video of 1080 by 1080 came in 720 by
720, so no size is given. Larger ones exist as separate files for picture
and sound, which `dash_manifest_xml_string` names and
`client_options::largest_video` takes. Not every video has one: those of
some posts end at 720 there too, in AV1.

The photos carry no EXIF data, only a mark of Facebook's own. The preview
of a post without a photo shows the author's picture; its path has a
directory that ends in `-1`, photos have `-6`.

## Missing posts

A post that is deleted, private or was never there has status 200 and a
page without `og:` tags: `unavailable`. The three cases cannot be told
apart. The page for embedding says that the post is no longer available,
which becomes `login_required`, since a bare ID may belong to a post that
is there.

## Rate limits

Not known. Several hundred requests for posts were answered within a day.
Of some 20 pages of profiles, asked for within a few minutes, 12 were redirected to the
login page, while posts went on to be shown; whether that was a limit or
is how those pages always answer has not been found out.

## Not supported

- posts behind a login: `cookies-login`

## Measurements

On 2026-12-23, without a login, from an address of a data center:

- The variant of a post's page with the data came in 16 of 28 requests
  with a browser's headers, and in none of 5 without.
- Posts with 1, 2, 4, 8 and 10 photos. The album's page came with its
  list in 6 of 6 requests, for albums of 1, 2 and 10. No album that needs
  a second page was seen, and none with a video past the fifth item.
- Five links of the share button, of the forms without a letter and with
  `p` and `r`; `v` has not been seen.
- One post with a link to another site.
- The page of a video had the data in 6 of 6 requests, for two videos,
  one of them from 2014.
- Two posts in public groups, one with a photo and a video, one with
  three videos. No page of a group's post came without the data; what
  such a preview holds is an assumption.

- Two posts that share another one with a photo, one with a text of its own
  and one without, on 2026-12-25. Shared videos, albums and posts of
  groups have not been seen, nor what the page says when the shared post
  is deleted or private; the module takes them to look like others.

- On 2026-12-28 every page of a post had its data: 64 pages that were asked for
  by themselves, and 12 fetches that took one page each. It is not known
  whether Facebook has stopped sending the other variant for good.

- Seven old links to `fb.watch` on 2026-12-25. Five gave their video, one
  of them tried with a program's own `User-Agent` too; the two others got
  the same answer as codes that were made up.

Attachments of other kinds have not been seen; the module recognizes them
by what they lack.

On 2026-12-25, from the same place: the profiles of three authors of posts
in groups, three times each. Two redirected to the user name every time,
one with a number and one with a `pfbid` code for an ID; the third
answered with a page that has no name in it. A program's own `User-Agent`
got the redirect as well.
