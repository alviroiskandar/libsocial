# 6. Saving

### Files and names

`client.save(post, directory)` writes into an existing directory:

| File | Content |
|---|---|
| `<platform>-<id>-<n>.<ext>` | the media, `<n>` counting from 1 in the post's order |
| `<platform>-<id>.txt` | the text, when there is any, without a title |
| `<platform>-<id>-shared-<n>.<ext>`, `<platform>-<id>-shared.txt` | the same of the post that it shares |
| `<platform>-<id>.json` | the metadata, of both |

`<id>` is the post's own ID, not the one in the link, so the same post
gets the same names whichever link it was fetched by. It consists of
letters, digits, `-` and `_`; a post with any other ID is not saved.
Nothing else a platform sends becomes part of a name.

The files of a shared post have the ID of the one that shares it: two
posts that share the same one do not get in each other's way, and what was
saved by one call is known by its names.

The directory is not created. A mistyped path should be an error, not a
new directory.

### File types

The extension comes from the first bytes of the file. The platforms'
own hints are not reliable: Instagram serves JPEG files from paths that
end in `.heic`. A file of an unknown type, or an HTML page where a
photo should be, is an error, and so is sound alone from a platform whose
posts have photos and videos.

Media are saved as served and never converted. The platforms have
re-encoded them and removed the camera's metadata (EXIF) long before,
so the uploaded original cannot be had; what the served file does carry
stays in it.

A video whose sound is in a file of its own (section 5, Videos in two
files) is joined with it into an ordinary MP4 file. The compressed
samples are copied as they are; only the index of where they lie is new.

### Writing

Each file is written under a temporary name in the same directory and
renamed when all of them are complete, the metadata file last: a
directory never shows half a file, and a metadata file means that the
save is whole. When something fails, the temporary files are removed.

Existing files are not overwritten; the call fails with
`already_exists` before it downloads anything. `save_options::overwrite`
allows it. A post can be edited or deleted, and an older copy may be the
only one left.

A media file's modification time is the `Last-Modified` time that the
server gives for it.

What yt-dlp downloads goes to a temporary directory, since it makes several
files on the way. The file that it names in the end is treated like the others,
and the directory is removed with all else in it. While yt-dlp works, the
library looks at the sizes there a few times a second, and ends it when a file
is over the limit or none grows any more: yt-dlp only knows the size that a
server announces.

### The metadata file

A JSON object with what is known of the post: platform, ID, address,
the link it was fetched by, author, title, text, time, whether it is complete and what is missing, the links
that it shows, and for each media file its name, type, size in
pixels and bytes, and the platform's description of it. The post that it
shares is an object of the same form in `shared`. Times are in
UTC, as `2026-01-31T12:00:00Z`. Fields that are not known are left out
rather than written empty.

The media's addresses are left out: they are signed for a limited time
and dead soon after.
