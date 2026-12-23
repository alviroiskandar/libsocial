# TODO

Open work for libsocial. Each item is one row in this file and one
detail file under [todo/](todo/). The design that the items implement is
in [design.md](design.md), an index of the files under
[design/](design/). An item updates the sections it changes, and records
each decision it makes as a new file under
[design/decisions/](design/decisions/).

## Rules

### Identifiers

- An item is known by its slug: lowercase letters, digits and hyphens
  (`[a-z0-9]+(-[a-z0-9]+)*`), used once in the list. It is never a
  number, so that removing an item leaves the names of the others alone.
- Its detail file is `docs/todo/<slug>.md`, and starts with `# <slug>`.
- Commit messages and discussions name an item by its slug, for example
  "Implements `http-client` from docs/TODO.md".

### Rows

- An item has one row, in exactly this form:

      - [`<slug>`](todo/<slug>.md): <short description>

- The description is a single sentence. Reasons, scope, notes and
  dependencies go into the detail file.
- A row stands in the section of its area, in the order the items are
  best worked on: what others depend on comes first. An item that would
  be nice to have, but that nothing waits for, ends with "(optional)".

### Adding an item

1. Pick a slug that is not taken (`ls docs/todo/`).
2. Write `docs/todo/<slug>.md` from the template below.
3. Add the row to the section of its area.
4. Commit both together.

### Removing an item

- A finished item's row and file are deleted by the commit that
  completes the work, or by the last commit of its series.
- When a part of it is finished, the detail file is cut down to what is
  left, and the row stays.
- An item that is given up is deleted as well; the commit message says
  why.
- Look for items that depend on it before deleting it
  (`grep -rn '<slug>' docs/`), and update them.
- Finished items stay in the history of the repository. This list has
  the open ones only.

### Checking the list

`make check-todo` (scripts/check-todo.py) checks that rows and detail
files belong together, that rows have the form above, that a detail
file starts with its slug and has the sections of the template, that an
item's dependencies are listed before it, and that the documentation is
plain ASCII. It prints nothing when all is well.

### Detail file template

    # <slug>

    <One paragraph: what this item delivers.>

    ## Why

    <Why it matters; what is missing or breaks without it.>

    ## Scope

    <What is in, and what is left to other items.>

    ## Design notes

    <Decisions, constraints, pointers into the design ("design.md
    section N, Name"), pitfalls, what was measured or ruled out. May be
    left out when there is nothing to note.>

    ## Depends on

    <A list of the slugs that have to land first, or "Nothing.">

    ## Done when

    <Conditions that can be checked: commands that pass, behavior seen.>

## Library

- [`project-skeleton`](todo/project-skeleton.md): The CMake project with its tests, installation and first documents.
- [`parsing-helpers`](todo/parsing-helpers.md): Readers of URLs, HTML, JSON, HTTP dates and file types for untrusted input.
- [`http-client`](todo/http-client.md): The replaceable HTTP client, its libcurl backend, and the rules for redirects, hosts and limits.
- [`client-core`](todo/client-core.md): The C++ API's types, errors and client, and the table of platform modules.
- [`save-post`](todo/save-post.md): Save a post's media, text and metadata as files.
- [`c-api`](todo/c-api.md): The C API with its manual pages, and examples in C and C++.
- [`rate-limiting`](todo/rate-limiting.md): Find out how many requests the platforms accept, and recognize their refusals.
- [`cookies-login`](todo/cookies-login.md): Fetch what a logged in user may see, with the cookies of their session (optional).
- [`fuzz-parsers`](todo/fuzz-parsers.md): Fuzz everything that reads untrusted input (optional).

## Facebook

- [`facebook-photo-posts`](todo/facebook-photo-posts.md): Fetch public Facebook posts with a text and a photo, by every form of link.
- [`facebook-multi-photo`](todo/facebook-multi-photo.md): Fetch all photos of a post that has several.
- [`facebook-video`](todo/facebook-video.md): Fetch videos and reels.
- [`facebook-share-links`](todo/facebook-share-links.md): Take the links of the share button and of posts in public groups.

## Instagram

- [`instagram-photo-posts`](todo/instagram-photo-posts.md): Fetch public Instagram posts with a text and one or more photos.
- [`instagram-video`](todo/instagram-video.md): Fetch reels and the videos in posts.

## Other platforms

- [`platform-threads`](todo/platform-threads.md): Fetch public posts from Threads.
- [`platform-x`](todo/platform-x.md): Fetch public posts from X, formerly Twitter.

## Project

- [`live-tests`](todo/live-tests.md): Tests that fetch real posts, on request.
- [`ci-pipeline`](todo/ci-pipeline.md): Run every check for each push and pull request.
