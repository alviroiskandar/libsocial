# cookies-login

Let a program pass the cookies of a logged in browser session, to reach
posts that its user may see but the public may not.

## Why

Without a login, private posts, posts for friends and members of a
group, and Facebook links with the bare ID of a post cannot be fetched
(`login_required`).

## Scope

- Reading a cookie file in the Netscape format, which browsers'
  extensions and curl write.
- Sending the cookies only to the hosts they belong to.
- What changes in the pages of a logged in user, for each platform.

## Design notes

- Cookies of a session are credentials: whoever has them is the user.
  They must not show up in messages, metadata files or tests.
- The platforms may lock an account that is used by a program. The
  documentation has to say so before it says how.
- Until this is done, no request carries cookies (design.md section 7,
  What a request tells the platform).

## Depends on

- `http-client`

## Done when

- A post that is only visible to friends is fetched with cookies, and
  fails with `login_required` without them.
