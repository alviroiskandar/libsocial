# Decision log: 2026-12-23, larger videos are an option

Facebook, Instagram and Threads have the complete file of a video in 720
pixels at most. In 1080 they have picture and sound apart. Every 1080
version that was seen is in VP9: those of 15 out of 20 videos on
Instagram, and of 4 out of 8 that were looked at on all three platforms.

- **Not the default.** VP9 in an MP4 file plays in browsers, VLC and on
  Android, but not in every player, Apple's among them. A program that
  saves videos for people should not hand out files that some cannot
  open, unless it was told to. `client_options::largest_video` tells it.
- **Joined by code of our own.** The files have a simple and regular
  form. Joining them is copying samples and writing an index. libavformat
  does that too, at the price of a large dependency for every program
  that uses the library, most of which never need it.
- **An ordinary file as the result**, with one index at its beginning.
  Writing the fragments one after the other would have been less code,
  but some players do not open such files, or cannot seek in them.
- **Refuse rather than guess.** A file that is not built as expected
  fails with `layout_changed`. A video whose sound is out of step would
  look like a good one.

The joined files were compared with their sources by ffmpeg: it decodes
them without an error, and finds the same packets at the same times.
