# The API

How to use libsocial from a program. What stands behind it is in
design.md section 3, The public API.

## C++

`#include <libsocial/libsocial.hpp>`; everything is in the namespace
`libsocial`. The headers describe each field and function.

### Fetching a post

```cpp
#include <libsocial/libsocial.hpp>

#include <iostream>

int main(int argc, char **argv)
{
	libsocial::client client;
	libsocial::post post;

	if (argc != 2)
		return 2;
	if (libsocial::error e = client.fetch(argv[1], &post)) {
		std::cerr << e.message() << "\n";
		return 1;
	}
	std::cout << post.author.name << ": " << post.text << "\n";
	for (const libsocial::media_item &m : post.media)
		std::cout << m.url << "\n";
	if (!post.complete)
		std::cerr << "incomplete: " << post.missing << "\n";
	return 0;
}
```

- `fetch()` blocks until the post is there or the call has failed. It
  changes the post only on success.
- Look at `complete` before you treat a post as the whole of it.
- `shared` is the post of someone else that this one shares, or null. It
  is a `post` as well, with its own author, text and media.
- `links` are pages that the post shows a preview of. Their addresses need
  not be in the text.
- The addresses of the media work for a limited time, in the order of
  days. Download them soon, and do not store the addresses.
- A `client` belongs to one thread at a time. Use one per thread.

### Saving it

```cpp
libsocial::saved_files files;

if (libsocial::error e = client.save(post, "downloads", {}, &files))
	std::cerr << e.message() << "\n";
for (const std::string &path : files.media)
	std::cout << path << "\n";
```

The directory has to exist. It gets the media as
`facebook-<id>-1.jpg` and so on, the text as `facebook-<id>.txt`, and
what else is known as `facebook-<id>.json`. What belongs to a shared post
is named `facebook-<id>-shared-1.jpg` and so on. If files of the post are
there already, the call fails with `already_exists`; set
`save_options::overwrite` to replace them. A failed call leaves no files
behind.

### Errors

A function that can fail returns an `error`, which is true when
something did. `code()` is for the program, `message()` for people:

```cpp
switch (e.code()) {
case libsocial::errc::unavailable:	/* deleted or not public */
case libsocial::errc::login_required:	/* not public, or refused for now */
	break;
case libsocial::errc::rate_limited:	/* wait before the next one */
case libsocial::errc::timed_out:	/* may work the next time */
	break;
case libsocial::errc::layout_changed:	/* libsocial needs an update */
	break;
default:
	break;
}
```

`retry_after()` says how many seconds the platform asked to wait, or 0 if
it did not say. Wait that long before the next request to that platform,
for all posts and all clients of the program.

design.md section 3, Errors, lists all codes.

### Options

```cpp
libsocial::client_options options;

options.user_agent = "my-program/1.0";
options.max_media_size = 50 << 20;

libsocial::client client(options);
```

`options.largest_video = true` takes videos of Facebook, Instagram and
Threads in more than 720 pixels, where there are any. They come in VP9,
which browsers, VLC and Android play and Apple's own players may not, and
with picture and sound apart: `media_item::sound_url` is set then, and
`save()` joins the two into one MP4 file.

`options.find_username = true` looks for the user name of an author on
Facebook when the post's page leaves it out, as it does in groups. That
is one more request for such a post, and not every profile tells.

`options.request_interval` keeps the requests of a client to one platform
apart, for programs that fetch many posts. How many the platforms accept
is not known, and a pause makes a refusal less likely, no more.

With a `user_agent` of its own a program is honest about what it is, and
gets less: [platforms.md](platforms.md) says for each platform what is
missing then.

### Recognizing links

`platform_of(link)` returns the platform that a link to a post belongs
to, or `platform_id::unknown`, without sending a request. A program that
looks for links in a text can ask it which ones to fetch. It does not know
YouTube, which not every client takes; `client.platform_of(link)` answers for
one client, in C `libsocial_client_platform_of()`.

### Another HTTP client

libcurl sends the requests unless told otherwise. If the library was built
with another client ([development.md](development.md), Building),
`options.http = libsocial::make_http_client(libsocial::http_backend::asio)`
takes that one; the result is null if the library lacks it. In C it is
`libsocial_client_set_http_backend()`.

A class derived from `http_client` (`<libsocial/http.hpp>`) and passed in
`client_options::http` sends all requests. It makes one request, a GET or
a POST, per call and passes on the answer; redirects, checks of the hosts and limits
of size are the library's.

### YouTube and yt-dlp

YouTube is fetched with the help of
[yt-dlp](https://github.com/yt-dlp/yt-dlp), a program that you install
beside the library. A client uses it only if it is told to:

```cpp
libsocial::client_options options;

options.ytdlp.enabled = true;
options.ytdlp.path = "/opt/yt-dlp/yt-dlp";	/* else found in PATH */
options.ytdlp.js_runtime = "node";		/* else deno */
options.ytdlp.cookies = "/var/lib/program/cookies.txt";
options.ytdlp.arguments = { "--retries", "3" };
options.ytdlp.environment["TMPDIR"] = "/var/tmp";
options.ytdlp.log = [](const std::string &line) {
	std::cerr << line << "\n";
};
```

`fetch()` and `save()` then take links to videos on YouTube like any others;
`post.title` is the title and `post.text` the description. `ytdlp.format = "ba"`
gives the sound alone. `<libsocial/ytdlp.hpp>` describes each field. What to know
first:

- **YouTube refuses many servers.** From a data center, expect
  `login_required` ("not a bot") until you give yt-dlp cookies or a proxy.
- **Keep yt-dlp up to date.** When a platform changes, a new yt-dlp is what
  helps, not a new libsocial.
- **YouTube wants a JavaScript runtime**: deno, or another one that
  `js_runtime` names. Without ffmpeg, videos come in small sizes only.
- **Nothing from outside belongs in the options.** Arguments can make yt-dlp
  run other programs. The links that you pass to `fetch()` are safe: only
  the ID in them reaches yt-dlp.
- **yt-dlp inherits the environment**, with whatever secrets are in it.
  `unset_environment` leaves variables out, and `inherit_environment = false`
  all of them; give it `PATH` and `HOME` then.
- **A call takes seconds**, and up to `timeout`.
- The `log` is where yt-dlp says what is wrong with its installation, for
  example that it found no ffmpeg.

Everything else that yt-dlp can do is one function away:

```cpp
libsocial::ytdlp_result result;

if (libsocial::error e = libsocial::run_ytdlp(options.ytdlp,
		{ "--write-subs", "--skip-download", "--", link }, &result))
	std::cerr << e.message() << "\n";
```

It runs yt-dlp with the options above and these arguments, waits for it, and
returns its status and outputs; a failure that yt-dlp reports is an error with
a code that fits. Put `--` before a link that comes from someone else.
`ytdlp_version()` finds out whether yt-dlp is there at all:
`errc::program_missing` means that it is not.

In C, `libsocial_client_set_ytdlp()` and the functions beside it set the same
options, and `libsocial_ytdlp_run()` runs it.

## C

`#include <libsocial/libsocial.h>`. The manual pages describe every
function: start with `man libsocial`, or `man -l man/libsocial.3` in the
source tree. `examples/fetch.c` is a whole program.

```c
struct libsocial_client *client;
struct libsocial_post *post;

if (libsocial_client_new(&client))
	return 1;
if (libsocial_fetch(client, link, &post)) {
	fprintf(stderr, "%s\n", libsocial_client_error(client));
} else {
	puts(libsocial_post_text(post));
	libsocial_save(client, post, "downloads", 0, NULL);
	libsocial_post_free(post);
}
libsocial_client_free(client);
```

- Functions that can fail return 0 or a `LIBSOCIAL_ERR_*` code with the
  same meaning as in C++.
- What a function returns as a `const char *` belongs to the post, the
  client or the list it was asked of.
- `libsocial_post_shared()` returns a post that belongs to the other one:
  do not free it.
- A client belongs to one thread at a time.
