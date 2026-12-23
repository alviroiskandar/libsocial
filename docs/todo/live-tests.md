# live-tests

Tests that fetch real posts from the platforms, on request.

## Why

Fixtures show that the modules read the pages of the day they were
taken. Only a real request shows that a platform has changed.

## Scope

- `make test-live`, with the links in environment variables and nothing
  about them in the repository: several links to one post have to give
  the same post and the same files.
- Never part of `make test` or `make ci`.

## Depends on

- `save-post`
- `facebook-photo-posts`
- `instagram-photo-posts`

## Done when

- `make test-live` passes with a post of each platform, and
  `docs/development.md` says how to run it.
