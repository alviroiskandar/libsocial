# Threads

Public posts are fetched whole: the text, photos in full size, and
videos with sound, at most 720 pixels wide unless the program asks for
larger ones. A post that quotes another
one, or has a poll, a voice note or an animated picture, comes back
incomplete.

## Links

| Link | |
|---|---|
| `/@<user>/post/<code>` | requested as it is |
| `/t/<code>`, `/post/<code>` | requested as `/t/<code>`, which redirects to the form above |
| `/share/<code>` | a link of the share button; where it redirects to says the post |

Hosts are `threads.com` and `threads.net`, with or without `www`;
requests go to `www.threads.com`. A wrong user name redirects to the
right one. The code is the post's ID, `post.id`, and consists of letters,
digits, `-` and `_`.

Each part of a thread by one author is a post with a link of its own.
The link of a single photo of a post opens too, as a page that does not
name the post it belongs to; such a post is marked incomplete.

The links of the app's share button have a code of their own, which is
not the post's, and in which upper and lower case differ. Threads answers
with a redirect to `/@<user>/post/<code>`, with a mark in the parameter
`xmt` that is the same every time. The module takes the address out of
the redirect without following it and requests it without the mark, so
such a link takes one request more.

## Access

Public posts are shown without a login to requests with a browser's
headers. A program's own `User-Agent` gets the tags of a link preview,
whose image can be the author's picture; the call fails with
`layout_changed` then. Shared links redirect for it as well.

## Pages

In a `script` element of the type `application/json`, the post is what
an object `data` holds as `media`, with the code in `code`. The code
alone does not tell it: a reply that quotes the post has a copy of it
with the same code. Replies (`direct_replies`), other parts of the
thread (`self_thread`, `containing_thread`) and suggestions
(`relatedPosts`) are whole posts of the same form.

| Field | |
|---|---|
| `user` | `pk`, `username`, `full_name`, which can be empty |
| `caption.text` | the whole text, with mentions and links in it |
| `taken_at` | the time |
| `media_type` | 1 photo, 2 video, 8 several, 19 text |

The media have the form that they have on Instagram
([instagram.md](instagram.md), Pages).

What else a post can hold is in `text_post_app_info`:

- `share_info.quoted_attachment_post`: a photo or video of another
  account, put into the post without a quote. A reader sees it as the
  post's, so it is returned as such. Its text belongs to the other
  account and is not returned.
- `share_info.quoted_post`: a quoted post, which makes the post
  incomplete.
- `link_preview_attachment`: the preview of a page elsewhere. Its `raw_url`
  and `title` go into `post.links`; its picture is left out.
- `linked_inline_media`: the media of a post that a link leads to. They
  are left out, and nothing is missing without them.
- `..._attachment_info`: polls and others. Any that is set makes the post
  incomplete.

## Media

As on Instagram ([instagram.md](instagram.md), Media), on hosts below
`cdninstagram.com`. Photos are JPEG or WebP. Videos have their size
beside the address, sometimes. Seven of 13 videos were uploaded in more
than the 720 pixels of the complete file, and can be had with
`client_options::largest_video`.

## Missing posts

`/@<user>/post/<code>` of a post that is not there redirects to the front
page with `?error=invalid_post`. That page is full of other people's
posts and is not requested. `/t/<code>` does not redirect then, and its
page has no post. Both are `unavailable`.

`/share/<code>` with a code that does not exist does not redirect either,
and its page does not say why (`unavailable`). A shared link that
leads to something else than a post, such as a profile, is
`unsupported_url`.

## Rate limits

Not known. 47 pages in seven minutes were answered.

## Not supported

- polls, voice notes, animated pictures and quoted posts

## Measurements

On 2026-12-23, without a login, from an address of a data center: 25 of
26 requests with a browser's headers had the data, for 12 posts, and none
of 5 with others. The one failure was a broken connection. Reposts, long
texts as attachments, private posts and posts known to be deleted have
not been seen.

On 2026-12-28, from the same kind of address: one shared link, of a post
with a text, redirected to it in all of six requests, one of them with a
program's own `User-Agent`. Three codes that were made up did not. Shared
links to profiles and to deleted or private posts have not been seen; the
module takes them to redirect like others.
