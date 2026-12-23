# 6. Saving

### Files and names

`client.save(post, directory)` writes into an existing directory:

| File | Content |
|---|---|
| `<platform>-<id>-<n>.<ext>` | the media, `<n>` counting from 1 in the post's order |
| `<platform>-<id>.txt` | the text, when there is any |
| `<platform>-<id>.json` | the metadata |

`<id>` is the post's own ID, not the one in the link, so the same post
gets the same names whichever link it was fetched by. It consists of
letters, digits, `-` and `_`; a post with any other ID is not saved.
Nothing else a platform sends becomes part of a name.

The directory is not created. A mistyped path should be an error, not a
new directory.

### File types

The extension comes from the first bytes of the file. The platforms'
own hints are not reliable: Instagram serves JPEG files from paths that
end in `.heic`. A file of an unknown type, or an HTML page where a
photo should be, is an error.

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

### The metadata file

A JSON object with what is known of the post: platform, ID, address,
the link it was fetched by, author, text, time, whether it is complete and what is missing, the links
that it shows, and for each media file its name, type, size in
pixels and bytes, and the platform's description of it. Times are in
UTC, as `2026-01-31T12:00:00Z`. Fields that are not known are left out
rather than written empty.

The media's addresses are left out: they are signed for a limited time
and dead soon after.
