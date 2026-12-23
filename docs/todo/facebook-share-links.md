# facebook-share-links

Take the links that Facebook's share button makes, and those of posts in
public groups.

## Why

The app hands out `/share/p/<code>/` by default, so these are the links
people paste most. They fail with `unsupported_url`.

## Scope

- `/share/p/<code>/`, `/share/r/<code>/`, `/share/v/<code>/` and
  `/share/<code>/`: whether they redirect to the permalink without a
  login.
- `fb.watch/<code>/`, the short links of videos.
- `/groups/<group>/posts/<id>/` and `/groups/<group>/permalink/<id>/`.

## Depends on

Nothing.

## Done when

- A share link and a public group's post are fetched, or
  `docs/platforms/facebook.md` says why they cannot be.
