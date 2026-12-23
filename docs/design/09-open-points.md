# 9. Open points

- **X and Threads** (`platform-x`, `platform-threads`): what they serve
  without a login has not been looked at. X may need a guest token,
  which would be the first request that depends on an earlier one's
  answer.
- **Facebook posts with several photos** (`facebook-multi-photo`): how
  the page's JSON lists them is not known. Until it is, such a post
  comes back incomplete.
- **Facebook's videos** (`facebook-video`): which addresses the pages
  name, and whether sound and picture come in one file. Until then a
  post with a video comes back incomplete.
- **Videos in full size** (`video-full-quality`): Instagram has them in
  more than 720 pixels only as separate files for picture and sound.
- **Facebook's share links** (`facebook-share-links`): `/share/p/...`
  names no ID at all, only a code that Facebook redirects.
- **A bare ID of a Facebook post** (`cookies-login`): `/<id>` works for
  a photo's ID. For a post's, the page for embedding has no answer, and
  Facebook asks for a login. Cookies that the user provides would solve
  this and give access to what they may see, at the price of handling
  credentials and of risking their account.
- **Rate limits** (`rate-limiting`): how many requests the platforms
  accept is not known, and whether libsocial should space its own.
- **The C++ ABI after 1.0**: whether `post` stays a plain struct, or
  hides its fields to keep its layout.
