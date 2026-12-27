# YouTube

Public videos, shorts and streams that are over are fetched by way of
[yt-dlp](https://github.com/yt-dlp/yt-dlp) (design.md section 10, yt-dlp), if
the client may use it: the title, the description, the author, the time and
the video, or its sound alone. Everything YouTube serves is read by yt-dlp;
this file is about what the module makes of it.

## Links

| Link | |
|---|---|
| `/watch?v=<id>` | requested as it is, without the other parameters |
| `/shorts/<id>`, `/live/<id>`, `/embed/<id>`, `/v/<id>`, `/e/<id>` | requested as `/watch?v=<id>` |
| `https://youtu.be/<id>` | the same |

Hosts are `youtube.com` with or without `www`, `m` or `music` before it, and
`youtube-nocookie.com` with or without `www`. The ID, `post.id`, has eleven
letters, digits, `-` and `_`. `/embed/videoseries` and `/embed/live_stream`
have words of the same length there and name no video.

Playlists, channels and posts of the community are not taken. Of a video in a
playlist, only the video is.

`platform_of()` does not know these links, since a client without options
does not take them. `client::platform_of()` does.

## Access

YouTube refuses addresses that it takes for a program's, those of data
centers above all, with "Sign in to confirm you're not a bot"
(`login_required`). What yt-dlp's documentation names against that are
cookies of an account, for which `ytdlp_options::cookies` is there, and an
address of another kind, `ytdlp_options::proxy`. An account that is used by a
program may be blocked.

YouTube's addresses are signed by JavaScript, which yt-dlp has to run: it
needs deno, or another runtime that `ytdlp_options::js_runtime` names. Without
one, it says that formats may be missing.

## Pages

yt-dlp is asked for `--dump-single-json`. From the object that it prints:

| Field | |
|---|---|
| `title`, `description` | the title and the text |
| `channel_id`, `channel`, `uploader_id`, `uploader_url` | the author; the user name is `uploader_id` without its `@` |
| `timestamp` | the time |
| `live_status` | `is_live` and `is_upcoming` are `unavailable`; `post_live` makes the post incomplete |
| `url`, `vcodec`, `width`, `height` | the file |
| `requested_formats` | instead, when picture and sound are apart |

The description is not repeated when a post is saved: the object is kept until
the next video is fetched, and given back with `--load-info-json`, so that
saving asks YouTube only for the video itself. When its addresses have
expired, yt-dlp starts from the link once more.

## Media

The default is yt-dlp's own choice for files that play everywhere (`-t mp4`):
H.264 with AAC, in an MP4 file, as large as there is in that format. With
`client_options::largest_video` it is the best of any format, and
`ytdlp_options::format` chooses freely. `ba` gives the sound alone, which is
`media_type::audio`.

Larger videos have picture and sound apart, and yt-dlp joins them with ffmpeg.
Without ffmpeg it takes a file that has both, which is a small one, and says so
in the log.

yt-dlp downloads the video, not the library: `media.url` and `sound_url` are
where it is, for a program that wants to know, but YouTube may refuse or slow
down who asks for them otherwise. What yt-dlp makes beside the video, such as
subtitles, is not kept; `run_ytdlp()` is for that.

## Missing posts

What yt-dlp says about a video that is private, deleted, for members or not
for this country is `unavailable`. One that wants a login because of the
viewer's age is `login_required`.

## Rate limits

`rate_limited` when yt-dlp says that YouTube limits the session, "for up to an
hour". `client_options::request_interval` keeps yt-dlp's requests apart as well.

## Not supported

- streams that are not over, playlists, channels, community posts, comments
- subtitles, except with `run_ytdlp()`

## Measurements

On 2026-12-28, with yt-dlp 2026.12.12, from an address of a data center, one
video: six of six runs were refused with "Sign in to confirm you're not a
bot", over IPv4 and IPv6 and with two other kinds of client that yt-dlp can
play. So no video has been fetched from YouTube itself with this module yet.
What is said above about the fields and about the wording of errors is from
yt-dlp's source, and how the program behaves was tried with a server of our own
in the place of YouTube's (`tests/network/test_real_ytdlp.cpp`).
