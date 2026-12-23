# rate-limiting

Find out how many requests the platforms accept, and decide whether
libsocial should space its requests.

## Why

A program that fetches many posts may get its address blocked for
everyone behind it. How many is many is not known.

## Scope

- What each platform answers when it has had enough: a status, a login
  page, or a page without the post. The last two must not be reported as
  `login_required` or `unavailable`.
- A minimum pause between requests to one platform, as an option, if the
  findings call for it.
- The findings in the platforms' files.

## Design notes

- Measuring this means provoking it. It should be done from an address
  that can afford to be blocked.

## Depends on

- `http-client`

## Done when

- Each platform's file says what is known, and the errors tell a rate
  limit from a missing post.
