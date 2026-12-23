# Decision log: 2026-12-23, Facebook's embed page resolves bare IDs

Without a login, Facebook answers `/<id>`, `/photo/?fbid=<id>`,
`/photo.php?fbid=<id>` and `/permalink.php?...` with a redirect to the
login page, and `fb.com/<id>` with one to `/<id>`. Following redirects
therefore never leads from these links to the post. The permalink with
an owner, `/<owner>/posts/<id>`, is served to everyone, but the owner is
not in the link.

Facebook has a page for showing a public post inside other web sites,
`/plugins/post.php?href=<address of the post>`. It is made for visitors
without an account, answers for `photo.php?fbid=<id>`, and links to the
post's permalink. libsocial asks it for the permalink, and then fetches
that as if it had been the link.

- The embed page itself is not enough: its photo is a small one, and the
  address is signed for that size.
- It does not know a bare *post* ID, only a photo's. Links with one end
  in `login_required`.
- Asking for `/<owner>/posts/<id>` with a made-up owner does not work:
  the page comes, without the post.
- The mobile sites, `m.facebook.com` and `mbasic.facebook.com`, send a
  bare ID to the login page as well.
