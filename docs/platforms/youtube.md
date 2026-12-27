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
centers and of Tor among them, with "Sign in to confirm you're not a bot"
(`login_required`). A proxy with a residential address helps, for which
`ytdlp_options::proxy` is there. yt-dlp's documentation also names cookies of
an account, `ytdlp_options::cookies`; an account that is used by a program may
be blocked.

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
`client_options::largest_video` it is the best of any format, which may come as
a Matroska file, and
`ytdlp_options::format` chooses freely. `ba` gives the sound alone, which is
`media_type::audio`, and is saved as `m4a` or `webm`. `arguments` can have it
converted: `{ "--extract-audio", "--audio-format", "mp3" }`.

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

On 2026-12-28, with yt-dlp 2026.12.12, node 26 as the JavaScript runtime and,
where it is named, ffmpeg.

From an address of a data center, all of six runs were refused with "Sign in to
confirm you're not a bot", over IPv4 and IPv6 and with two other kinds of
client that yt-dlp can play. One run through Tor got the same answer.

Through a proxy with a residential address, without cookies, every run was
answered:

| Asked for | Got |
|---|---|
| an old video that is in one file | saved, H.264 with AAC |
| a video of three minutes, and a short, with ffmpeg | saved in 1080 pixels, joined from two files |
| the same kind with `largest_video` | saved as a Matroska file, H.264 with Opus |
| `format` set to `ba`, for two videos | the sound alone, as `m4a` |
| the sound as WebM, and converted to MP3 with `arguments` | saved as `webm` and `mp3` |
| the recording of a stream | described, not saved |
| a video that is larger than `max_media_size` | `too_large`, before it was downloaded |
| a private one, a removed one, two that do not exist | `unavailable` |
| a stream that is live, one that is over and was not recorded | `unavailable` |
| one with a limit of age | `login_required` |

Describing a video took 10 to 12 seconds, and saving a short one 5 more, much
of it for the start of yt-dlp and the way through the proxy.

Not seen: videos for members, for other countries or behind a premiere, a
stream that is still being processed, addresses that have expired, and the
answer to too many requests. What is said about them above is from yt-dlp's
source.
