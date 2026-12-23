# save-post

`client.save()`: a post's media, text and metadata as files.

## Why

It is the purpose of the library.

## Scope

- Everything in design.md section 6, Saving.

## Design notes

- Renaming without replacing an existing file takes a hard link and an
  unlink; file systems without hard links need another way.

## Depends on

- `client-core`

## Done when

- Tests cover the names and contents, a type that contradicts the URL,
  an HTML page instead of a photo, existing files, a directory that is
  missing, and that a failure leaves no files behind.
