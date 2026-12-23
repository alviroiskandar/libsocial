# facebook-watch-links

Take links of the form `fb.watch/<code>/`, the short links of Facebook's
videos.

## Why

They fail with `unsupported_url`. Only old ones are left: on 2026-12-23
Facebook's app gave out `/share/...` links for everything.

## Scope

- Where they redirect to without a login.

## Design notes

- It takes a link that still works to find out; none was at hand.
- The module resolves the links of the share button from their redirect
  (`resolve_share()`); if these redirect as well, it is one more host.

## Depends on

Nothing.

## Done when

- Such a link gives its video, or `docs/platforms/facebook.md` says why it
  cannot.
