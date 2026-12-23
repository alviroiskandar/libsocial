# facebook-mixed-posts

Fetch the videos of Facebook posts that have photos and videos.

## Why

Such a post comes back incomplete: its photos are fetched, and each video
is named as an attachment that cannot be read.

## Scope

- How the list of the post's page and that of the album's page describe a
  video; the photos' fields will not do.
- Each video costs a request, for its page `/reel/<id>`, if the lists do
  not have the address of its file.
- The order of photos and videos.

## Design notes

- No such post has been seen. The module and its fixture assume that a
  video in the list has the type `Video` and an ID.

## Depends on

Nothing.

## Done when

- A public post with a photo and a video is saved whole, in its order.
