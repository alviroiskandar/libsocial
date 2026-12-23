# rate-limiting

Recognize how Facebook, Instagram and Threads refuse an address that has
asked too often.

## Why

Only the status 429 becomes `rate_limited`. A platform may instead send
the login page, or a page without the post, and then a public post fails
with `login_required`, `unavailable` or `layout_changed`.

## Scope

- What such a refusal looks like, and what tells it from a post that is
  not public or not there; a fixture for each kind.
- `rate_limited` for what can be told apart.

## Design notes

- No refusal has been seen for a post so far. Provoking one gets the
  address blocked, for others behind it as well, and for an unknown time;
  it is better to keep the page when one turns up in normal use. A block
  shows when a post that is known to be public fails.
- The numbers matter less than the form: they differ by address and
  change.
- Done already: the time to wait from headers, and a pause between
  requests (design.md section 4, When a platform has had enough).

## Depends on

Nothing.

## Done when

- A page of a refusal has been captured, and the module that it is of
  returns `rate_limited` for it.
