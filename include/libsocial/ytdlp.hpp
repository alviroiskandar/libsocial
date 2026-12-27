// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * yt-dlp (https://github.com/yt-dlp/yt-dlp), a program that some platforms
 * need: how a client is told to use it, and a way to run it for anything
 * else. docs/api.md, yt-dlp, is the guide.
 */
#ifndef LIBSOCIAL__YTDLP__HPP
#define LIBSOCIAL__YTDLP__HPP

#include <libsocial/error.hpp>
#include <libsocial/export.h>

#include <chrono>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace libsocial {

/*
 * Where a field names an option of yt-dlp, its manual says what the option
 * takes. An empty field leaves the option out.
 *
 * All of it is for the program that uses the library to decide. Arguments
 * can make yt-dlp run other programs and write files, so nothing that comes
 * from someone else may get in here.
 */
struct ytdlp_options {
	/*
	 * Whether fetch() and save() may run yt-dlp. Without it they start
	 * no program, and YouTube is not supported.
	 */
	bool					enabled = false;

	/* With a slash it is a path; otherwise it is looked for in PATH. */
	std::string				path = "yt-dlp";

	/*
	 * Any options of yt-dlp, one word each: {"--retries", "3"}. They
	 * go after those that the fields here stand for, so that they win.
	 * No links, and no "--".
	 */
	std::vector<std::string>		arguments;

	/*
	 * The environment is that of the calling program, unless the last
	 * field is false, without the variables in the second, and with
	 * those in the first.
	 */
	std::map<std::string, std::string>	environment;
	std::vector<std::string>		unset_environment;
	bool					inherit_environment = true;

	/*
	 * --format: "ba" for the sound alone, for example. The default is
	 * chosen to play everywhere, or by client_options::largest_video.
	 */
	std::string				format;

	/*
	 * --cookies: a file in Netscape's format. yt-dlp writes to it as
	 * well, so clients that work side by side need one each.
	 */
	std::string				cookies;

	/*
	 * What --proxy takes: "socks5h://user:password@host:port". yt-dlp
	 * gets it in its environment, where other users of the machine
	 * cannot see the password.
	 */
	std::string				proxy;

	/*
	 * --js-runtimes: "node", or "deno:/path/to/deno". YouTube needs one,
	 * and yt-dlp looks for deno alone by itself.
	 */
	std::string				js_runtime;

	/* --ffmpeg-location. Without ffmpeg videos are smaller. */
	std::string				ffmpeg;

	/* --cache-dir */
	std::string				cache_directory;

	/* Read yt-dlp's configuration files as well. */
	bool					use_config = false;

	/*
	 * How long yt-dlp may take, zero for as long as it likes. While a
	 * post is saved, the longest time in which no file grows.
	 */
	std::chrono::milliseconds		timeout{120000};

	/*
	 * Gets every line that yt-dlp writes to its standard error, such as
	 * warnings, on the thread and during the call that runs it.
	 */
	std::function<void(const std::string &)>	log;
};

struct ytdlp_result {
	/* 0 is success; -1 when the calling program ignores SIGCHLD. */
	int		status = -1;

	std::string	output;
	std::string	errors;	/* a long one lacks the beginning */
};

/* Whether this library was built with support for yt-dlp. */
LIBSOCIAL_API bool has_ytdlp(void) noexcept;

/*
 * Runs yt-dlp with these arguments after those of the options, whether it
 * is enabled there or not, and waits for its end. When it reports a
 * failure, that is the error, and the result is filled as well.
 */
LIBSOCIAL_API error run_ytdlp(const ytdlp_options &options,
			      const std::vector<std::string> &arguments,
			      ytdlp_result *out);

/* "2026.12.12". A way to find out whether yt-dlp can be run at all. */
LIBSOCIAL_API error ytdlp_version(const ytdlp_options &options,
				  std::string *out);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__YTDLP__HPP */
