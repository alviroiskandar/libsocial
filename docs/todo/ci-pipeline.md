# ci-pipeline

Run `make ci` for every push and pull request.

## Why

Every commit is supposed to build and pass its tests. That holds as long
as somebody checks it.

## Scope

- A workflow for GitHub Actions that installs the packages of
  `docs/development.md` and runs `make ci`, on the oldest supported and
  on a current distribution.
- Actions pinned by commit.
- The commit messages of the pushed range.

## Design notes

- The live tests stay out: the platforms would see the requests of a
  data center, and a change of theirs would fail the build of an
  unrelated commit.

## Depends on

- `project-skeleton`

## Done when

- A pull request shows the result, and a commit that breaks a test
  fails.
