# libsocial design

This document records what libsocial is made of and why. What is still
to be done is tracked in [TODO.md](TODO.md). When an implementation changes a decision made
here, update its files in the same series.

## How the design is kept

The design lives in the files under [design/](design/), one per
numbered section, named by its number and a short name
(`design/04-http.md`). Each file starts with its section number and
title. A section that grows past 1,000 lines becomes a directory as
well, with a file per subsection (`###`).

References in the code and the docs have the form "design.md section 4,
Redirects": the number of the section, then its subsection, which the
table under "Finding a section" maps to a file.

A change to the design edits the file of the section it changes. A
decision gets a file of its own under
[design/decisions/](design/decisions/), named
`YYYY-MM-DD-short-name.md` and starting with
`# Decision log: YYYY-MM-DD, <what it decides>`, rather than text
appended to a shared file; nothing else changes for it, so that
decisions made in parallel never touch the same file. Every other file
under design/ is linked from this index, which `make check-design`
checks.

What a platform serves, and its quirks, is not part of the design: it
changes when the platform does, and is in
[platforms.md](platforms.md), with a file per platform.

## Sections

- [1. Overview](design/01-overview.md): what libsocial is, its goals, what it leaves out for now and what the platforms allow.
- [2. Architecture](design/02-architecture.md): the layers, what happens in a call, the source tree, the dependencies and threads.
- [3. The public API](design/03-api.md): the C++ and C APIs, posts and their completeness, errors, versions and the ABI.
- [4. HTTP](design/04-http.md): the client interface that can be replaced, redirects, hosts, limits, the headers sent and the backends.
- [5. Platforms](design/05-platforms.md): what a platform module does, how it reads pages, the platforms and adding another.
- [6. Saving](design/06-saving.md): the files a post becomes, their names and types, writing them safely and the metadata file.
- [7. Security and limits](design/07-security.md): what is not trusted, what bounds a call, and what a request tells the platform.
- [8. Development workflow](design/08-development.md): branches, documentation, the build, the tests and their fixtures.
- [9. Open points](design/09-open-points.md): what is still to settle, each with the TODO item that is to settle it.
- [10. Other programs](design/10-programs.md): how the library runs another program, and what it makes sure of, and how it uses yt-dlp.

## Finding a section

| Section | Subsection | File |
|---|---|---|
| 1 | Overview | [design/01-overview.md](design/01-overview.md) |
| 1 | Goals | [design/01-overview.md](design/01-overview.md) |
| 1 | Non-goals for now | [design/01-overview.md](design/01-overview.md) |
| 1 | What the platforms allow | [design/01-overview.md](design/01-overview.md) |
| 2 | Architecture | [design/02-architecture.md](design/02-architecture.md) |
| 2 | Layers | [design/02-architecture.md](design/02-architecture.md) |
| 2 | A call, step by step | [design/02-architecture.md](design/02-architecture.md) |
| 2 | Source tree | [design/02-architecture.md](design/02-architecture.md) |
| 2 | Dependencies | [design/02-architecture.md](design/02-architecture.md) |
| 2 | Threads | [design/02-architecture.md](design/02-architecture.md) |
| 3 | The public API | [design/03-api.md](design/03-api.md) |
| 3 | C++ | [design/03-api.md](design/03-api.md) |
| 3 | C | [design/03-api.md](design/03-api.md) |
| 3 | Complete and incomplete posts | [design/03-api.md](design/03-api.md) |
| 3 | Posts that share another one | [design/03-api.md](design/03-api.md) |
| 3 | Errors | [design/03-api.md](design/03-api.md) |
| 3 | Versions and the ABI | [design/03-api.md](design/03-api.md) |
| 4 | HTTP | [design/04-http.md](design/04-http.md) |
| 4 | The client interface | [design/04-http.md](design/04-http.md) |
| 4 | Redirects | [design/04-http.md](design/04-http.md) |
| 4 | Hosts | [design/04-http.md](design/04-http.md) |
| 4 | Limits | [design/04-http.md](design/04-http.md) |
| 4 | When a platform has had enough | [design/04-http.md](design/04-http.md) |
| 4 | Request headers | [design/04-http.md](design/04-http.md) |
| 4 | The libcurl backend | [design/04-http.md](design/04-http.md) |
| 4 | The Asio backend | [design/04-http.md](design/04-http.md) |
| 4 | The crnet backend | [design/04-http.md](design/04-http.md) |
| 5 | Platforms | [design/05-platforms.md](design/05-platforms.md) |
| 5 | The module | [design/05-platforms.md](design/05-platforms.md) |
| 5 | Reading a page | [design/05-platforms.md](design/05-platforms.md) |
| 5 | Facebook | [design/05-platforms.md](design/05-platforms.md) |
| 5 | Instagram | [design/05-platforms.md](design/05-platforms.md) |
| 5 | Threads | [design/05-platforms.md](design/05-platforms.md) |
| 5 | X | [design/05-platforms.md](design/05-platforms.md) |
| 5 | YouTube | [design/05-platforms.md](design/05-platforms.md) |
| 5 | Videos in two files | [design/05-platforms.md](design/05-platforms.md) |
| 5 | Adding a platform | [design/05-platforms.md](design/05-platforms.md) |
| 6 | Saving | [design/06-saving.md](design/06-saving.md) |
| 6 | Files and names | [design/06-saving.md](design/06-saving.md) |
| 6 | File types | [design/06-saving.md](design/06-saving.md) |
| 6 | Writing | [design/06-saving.md](design/06-saving.md) |
| 6 | The metadata file | [design/06-saving.md](design/06-saving.md) |
| 7 | Security and limits | [design/07-security.md](design/07-security.md) |
| 7 | Untrusted input | [design/07-security.md](design/07-security.md) |
| 7 | What a request tells the platform | [design/07-security.md](design/07-security.md) |
| 8 | Development workflow | [design/08-development.md](design/08-development.md) |
| 8 | The build | [design/08-development.md](design/08-development.md) |
| 8 | Tests | [design/08-development.md](design/08-development.md) |
| 8 | Fixtures | [design/08-development.md](design/08-development.md) |
| 9 | Open points | [design/09-open-points.md](design/09-open-points.md) |
| 10 | Other programs | [design/10-programs.md](design/10-programs.md) |
| 10 | Running a program | [design/10-programs.md](design/10-programs.md) |
| 10 | yt-dlp | [design/10-programs.md](design/10-programs.md) |

## Appendix: decision log

The decision log is the directory
[design/decisions/](design/decisions/): one file per decision, named
`YYYY-MM-DD-short-name.md`, read in the order of the names, so that the
directory's listing is the log by date.
