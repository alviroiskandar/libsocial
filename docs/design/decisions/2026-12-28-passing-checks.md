# Decision log: 2026-12-28, checks for programs may be passed

Until now libsocial did not work around anything that a platform does to keep
programs out. That rule is dropped: a module may pass such a check when it can.

- Platforms put checks before visitors who only want to see a public post.
  YouTube signs the addresses of its videos with scripts, and whoever wants the
  video has to run them. Under the old rule YouTube could not be supported at
  all, with yt-dlp or without.
- What a program may download is for whoever runs it to know (section 1, What
  the platforms allow). The library cannot decide that for them, and the rule
  did not.

What stays as it was: a refusal that is left is reported and not hidden, calls
do not repeat requests until one gets through, and what is behind a login is
only for programs that bring cookies of their own.

Reddit was left out partly because of that rule
([decision](2026-12-24-no-reddit.md)). Its other reasons stand, and it stays
out for now.
