# shared-posts

A post on Facebook that shares another one comes with the other in
`post::shared`, in C `libsocial_post_shared()`, and counts as complete.
`save()` writes the other's text and media as `<platform>-<id>-shared...`
and describes it in the metadata file.

When Facebook sends only a preview of such a post, the text and the photo
in it may be the other's. `post::missing` says so now.

## Upgrade notes

- `libsocial_files_count()` counts the files of the shared post as well.
  They come before the metadata file, which is still the last.
