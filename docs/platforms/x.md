# X

Public posts are fetched whole: texts, also those over 280 characters,
photos in full size, and videos with sound. A post that quotes another
one comes back incomplete, without the other.

## Links

`/<user>/status/<id>`, `/i/status/<id>` and `/i/web/status/<id>`, on
`x.com` and `twitter.com`, with or without `www` or `mobile`. What
follows the number, as in `/photo/1`, does not matter, nor does a wrong
user name. The number is the post's ID, `post.id`; the link itself is
never requested.

## Access

Public posts are shown to visitors without a login by a query that wants
a guest token
([decision](../design/decisions/2026-12-23-x-guest-token.md)). The
request headers make no difference: a program's own `User-Agent` gets the
same.

## Pages

1. `POST https://api.x.com/1.1/guest/activate.json`, with the key of X's
   page in `Authorization`, answers `{"guest_token": "..."}`.
2. `GET https://api.x.com/graphql/<query>/TweetResultByRestId` with the
   post's ID and 13 switches in `variables`, the same key, and the token
   in `x-guest-token`. Without the switches the status is 422.

When posts fail with `layout_changed`, the key, the name of the query and
its switches have to be looked up again. They are in the scripts that
`https://x.com/<user>/status/<id>` loads: the key in `startup-*.js`, the
others where `TweetResultByRestId` is. They go into the constants at the
top of `platform/x/x.cpp`.

The post is at `data.tweet_result_by_rest_id.result`:

| Field | |
|---|---|
| `core.user_results.result` | the author: `rest_id`, `core.screen_name`, `core.name` |
| `details.created_at_ms` | the time |
| `details.full_text` | the text, with `display_text_range` for what a reader sees of it, counted in code points |
| `note_tweet.note_tweet_results.result.text` | the whole of a long text, which `full_text` cuts without a sign |
| `url_entities`, for a long text `entity_set.urls` | the addresses behind the `t.co` links, which the module puts back |
| `media_entities2` | photos, videos and animated pictures |

A quoted post is inside, with the same form (`quoted_tweet_results`).

Whether `full_text` writes `&` as `&amp;` is not known, since no post
with one was seen. The module decodes a text only when nothing in it
speaks against its being encoded.

## Media

**Photos** are on `pbs.twimg.com`. The address in the answer gives a
smaller one; with `?name=orig` it comes in the size that `original_info`
says. **Videos** are MP4 files on `video.twimg.com` in several sizes,
with sound; the one with the highest `bitrate` is as large as anything X
has. An animated picture is taken to be a video without sound; none was
seen. The addresses are not signed.

## Missing posts

A post that does not exist is answered with status 200 and no `result`.
One of a private account has the type `TweetUnavailable` with the reason
`Protected`. Both are `unavailable`.

## Rate limits

X says in its headers that a token may ask for 500 posts in 15 minutes.
The page keeps a token for 9000 seconds. The status 429 becomes
`rate_limited`, and the time in `x-rate-limit-reset` its `retry_after()`.

## Not supported

- quoted and shared posts, articles
- polls: whether the answer shows that a post has one has not been seen,
  so a post with one may come back as complete

## Measurements

On 2026-12-23, without a login, from an address of a data center, with
six posts: two texts, one with two photos, one with a photo and a quote,
one with a video, and long texts. Replies, shared posts, animated
pictures and descriptions of photos were not seen.
