# facebook-video

Fetch videos and reels from Facebook.

## Why

A post with a video comes back incomplete, without the video.

## Scope

- Links: `/reel/<id>`, `/watch/?v=<id>`, `/<owner>/videos/<id>`,
  `fb.watch/<code>`.
- Which addresses the page names, in which qualities, and whether sound
  and picture come in one file.

## Design notes

- If they only come apart, joining them needs a program such as ffmpeg.
  libsocial should then rather save both files, or take a lower quality
  that has both.

## Depends on

- `facebook-photo-posts`

## Done when

- A public video and a reel are saved with sound.
