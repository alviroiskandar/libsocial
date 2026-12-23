# 9. Open points

- **X's changes** ([decision](decisions/2026-12-23-x-guest-token.md)):
  the query that the module sends belongs to one version of X's page. How
  often it has to be looked up again will show.
- **A bare ID of a Facebook post** (`cookies-login`): `/<id>` works for
  a photo's ID. For a post's, the page for embedding has no answer, and
  Facebook asks for a login. Cookies that the user provides would solve
  this and give access to what they may see, at the price of handling
  credentials and of risking their account.
- **Rate limits** (`rate-limiting`): how many requests the platforms accept is not known, nor how a
  refusal looks that is not the status 429.
- **The C++ ABI after 1.0**: whether `post` stays a plain struct, or
  hides its fields to keep its layout.
