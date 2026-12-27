# yt-dlp

libsocial can use the program [yt-dlp](https://github.com/yt-dlp/yt-dlp) for
platforms that need it. It is off until a program enables it, with
`client_options::ytdlp` or, in C, `libsocial_client_set_ytdlp()`; fields and
functions beside it choose the program, its arguments, environment, cookies,
proxy and more. `run_ytdlp()`, in C `libsocial_ytdlp_run()`, runs it for
anything else. The build option `LIBSOCIAL_YTDLP` leaves all of it out.

Two errors are new: `program_missing` when yt-dlp cannot be started, and
`program_failed` when it fails for a reason that no other error fits.
