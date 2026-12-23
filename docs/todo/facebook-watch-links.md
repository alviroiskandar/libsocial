# facebook-watch-links

Take links of the form `fb.watch/<code>/`, the short links of Facebook's
videos.

## Why

They fail with `unsupported_url`.

## Scope

- Where they redirect to without a login.

## Design notes

- The module resolves the links of the share button from their redirect
  (`resolve_share()`); if these redirect as well, it is one more host.

## Depends on

Nothing.

## Done when

- Such a link gives its video, or `docs/platforms/facebook.md` says why it
  cannot.
