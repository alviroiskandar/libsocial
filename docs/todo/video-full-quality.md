# video-full-quality

Fetch videos of Facebook, Instagram and Threads in the size they were uploaded in.

## Why

The files with picture and sound in one are at most 720 pixels wide.
Three of four videos were uploaded in 1080.

## Scope

- Read the DASH manifest in the page (`video_dash_manifest`), and choose
  the best picture and the sound.
- Join the two files into one, without encoding them again.

## Design notes

- The manifest's files are fragmented MP4; the largest pictures are in
  VP9, the sound in AAC. Joining takes an MP4 muxer: a library such as
  libavformat is a heavy dependency, one of our own a few hundred lines.
- The address of the DASH file and that of the complete file can differ
  in the query alone.

## Depends on

Nothing.

## Done when

- A reel uploaded in 1080 is saved in 1080 with sound.
