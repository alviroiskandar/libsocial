# 5. Platforms

What each platform serves, how its links look and which quirks its
module works around is in [platforms.md](../platforms.md) and the files
it lists. This section is about what the modules have in common.

### The module

A module implements `platform_module`
(`src/libsocial/platform/platform.hpp`):

- `takes(url)`: whether a URL is a link to a post of this platform,
  decided from the URL alone.
- `fetch(context, url, post)`: get the post. The context has the fetcher,
  the client's options, and what the client remembers of the platform.
- `check_media(url)`: whether media may be downloaded from a URL.
- `needs_ytdlp()` and `download(context, item, directory, path)`: for a
  platform whose media yt-dlp downloads. Such a module takes links only from
  clients that may use yt-dlp.
- its name, which file names begin with, and its request headers.

The table of modules (`platform/registry.cpp`) lists them in an array.
Modules do not register themselves from static constructors: in a
static library the linker drops such objects silently, and the order of
their construction is not defined.

### Reading a page

The platforms' pages are programs that draw themselves from JSON, which
the page carries in `script` elements. Modules read that JSON rather
than the drawn page, because it has the data unabridged and named: the
full caption, the time in seconds, each photo's size.

The JSON is not a documented interface. Three rules keep a change of it
from turning into wrong results:

- **Find the post by its own ID.** A page also holds other people's
  posts, suggested ones, and shortened copies of the same post. The
  first caption found may be someone else's. A module takes the object
  that carries the post's ID and the fields it needs.
- **Look for objects, not for places.** The path from the root of the
  JSON to the post is long and full of generated names; the object
  itself changes less. A module searches for the object and uses fixed
  paths only inside it.
- **Doubt is not data.** A missing field, an attachment of an unknown
  kind or a count that does not match makes the post incomplete or the
  call fail (section 3, Complete and incomplete posts). A status of 200
  proves nothing: a deleted post, a login page and a post all come with
  it.

### Facebook

The module turns every form of link into a permalink with an owner,
`/<owner>/posts/<id>`, the one form that Facebook shows without a
login. A link that names only an ID, as `/<id>` and `/photo/?fbid=<id>`
do, is resolved through the page Facebook serves for embedding a post
in other sites, which names the permalink
([decision](decisions/2026-12-23-facebook-embed-as-resolver.md)).

The permalink's page comes in two variants, one with the post's JSON
and one with only the tags of a link preview, and which one comes
varies from request to request. The module asks again, a few times, for
the first one. If it never comes, it takes the caption and the photo of
the preview and marks the post incomplete.

Videos have a page of their own form, which needs no owner. Every link to
a video leads there, and a permalink whose page turns out to be that of a
video as well.

The page of a post in a group leaves out the author's user name. The
author's profile has it, which is asked for only if the program wants
that (`client_options::find_username`): it is one more request for
something that is not part of the post.

The page lists at most five photos of a post with more. The page of the
album has the others, for one more request.

### Instagram

Every form of link holds a shortcode, and the post's page is
`/p/<shortcode>/`. The module reads the media object of that shortcode,
and each item when the post has several. The preview's image is a
cropped thumbnail, so a page without the media object is an error, not
an incomplete post. The media objects are those that Threads has too, and
`platform/meta/` reads them for both.

### Threads

The page of a post has its data as Instagram's does. The post is what the
page's query returned as its one result; replies and suggested posts have
the same form.

### X

The page of a post is empty until its scripts have asked for the post.
The module asks as they do for a visitor without a login: it gets a guest
token, and with it the post
([decision](decisions/2026-12-23-x-guest-token.md)). The client keeps the
token for its next posts, and the module asks for another one when X
says that it has expired. Any other refusal is final.

### YouTube

The module checks the link, asks yt-dlp to describe the video, and has it
download the video (section 10, yt-dlp). What reaches yt-dlp of a link is
the video's ID alone, in an address that the module makes.

yt-dlp's description is kept until the next video is fetched and given back to
it for the download. That halves the requests to a platform that counts them,
and the file is the one that `fetch()` described.

`platform_of()` does not know YouTube: programs ask it which links to pass to
`fetch()`, and one that has not enabled yt-dlp would get an error for each.
`client::platform_of()` answers for the client.

### Videos in two files

Facebook, Instagram and Threads have a complete file of each video, in
H.264 and 720 pixels at most. What is larger they have for streaming only:
a manifest (MPEG-DASH) names files with the picture alone and one with the
sound. `platform/meta/dash.cpp` reads it, and `media/mp4_join.cpp` joins
the files ([decision](decisions/2026-12-23-larger-videos.md)).

The larger ones are taken only if the program asks for them
(`client_options::largest_video`), and only if picture and sound are both
there and the picture is larger than a complete file can be.

### Adding a platform

1. Find out what the platform serves without a login: its forms of
   links, its pages with browser-like and with other headers, where the
   data is, what a deleted post looks like. Measure more than once;
   pages vary between requests.
2. Write `docs/platforms/<name>.md` from the template in platforms.md.
3. Add `src/libsocial/platform/<name>/` with the module and a row in
   the table, and the platform's value to the enums of both APIs.
4. Add fixtures and tests (section 8, Fixtures), and a live test.
