# yt-dlp

libsocial fetches and saves videos on YouTube, by way of the program
[yt-dlp](https://github.com/yt-dlp/yt-dlp), which has to be installed. It is
off until a program enables it, with `client_options::ytdlp` or, in C,
`libsocial_client_set_ytdlp()`; fields and functions beside it choose the
program, its arguments, environment, cookies, proxy and more. `run_ytdlp()`, in
C `libsocial_ytdlp_run()`, runs it for anything else. The build option
`LIBSOCIAL_YTDLP` leaves all of it out.

Posts have a title now, `post::title`, in C `libsocial_post_title()`, and media
can be sound alone, `media_type::audio`. Two errors are new: `program_missing`
when yt-dlp cannot be started, and `program_failed` when it fails for a reason
that no other error fits.

`platform_of()` does not know links to YouTube, because not every client takes
them. `client::platform_of()`, in C `libsocial_client_platform_of()`, answers
for one client.
