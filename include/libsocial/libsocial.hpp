// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * libsocial for C++: fetch a social media post by its link, and save it.
 *
 *	libsocial::client c;
 *	libsocial::post p;
 *
 *	if (libsocial::error e = c.fetch(link, &p))
 *		std::cerr << e.message() << "\n";
 *
 * Nothing here throws but std::bad_alloc. docs/api.md is the guide.
 */
#ifndef LIBSOCIAL__LIBSOCIAL__HPP
#define LIBSOCIAL__LIBSOCIAL__HPP

#include <libsocial/error.hpp>
#include <libsocial/export.h>
#include <libsocial/http.hpp>
#include <libsocial/version.h>
#include <libsocial/ytdlp.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace libsocial {

/* The C API has the same numbers, which never change. */
enum class platform_id {
	unknown = 0,
	facebook = 1,
	instagram = 2,
	threads = 3,
	x = 4,
	youtube = 5,	/* only with client_options::ytdlp */
};

/* In lower case, as file names begin with it: "facebook". */
LIBSOCIAL_API const char *platform_name(platform_id p) noexcept;

/*
 * The platform that a link to a post belongs to; unknown when the fetch()
 * of a client without options would not take the link. Sends no request.
 */
LIBSOCIAL_API platform_id platform_of(const std::string &link);

enum class media_type {
	photo = 1,
	video = 2,
	audio = 3,	/* sound alone, when a program asked for that */
};

struct media_item {
	media_type	type = media_type::photo;

	/* The platform's ID of it, when it has one. */
	std::string	id;

	/* Where it is now. Platforms sign addresses for a limited time. */
	std::string	url;

	/*
	 * Set when the picture and the sound of a video are in files of
	 * their own: then this is that of the sound. client::save() joins
	 * them. Only with client_options::largest_video.
	 */
	std::string	sound_url;

	/* In pixels; 0 when it is not known. */
	int		width = 0;
	int		height = 0;

	/* What the platform says it shows, for those who cannot see it. */
	std::string	description;
};

/* A page elsewhere that the post shows a preview of. */
struct post_link {
	std::string	url;
	std::string	title;
};

/* Fields that are not known are empty. */
struct post_author {
	std::string	id;
	std::string	username;
	std::string	name;
	std::string	url;
};

struct post {
	platform_id		platform = platform_id::unknown;

	/* The post's own, whatever ID the link has. */
	std::string		id;

	/* The address to find it at, and the link it was fetched by. */
	std::string		url;
	std::string		source_url;

	post_author		author;

	/*
	 * Of its own, as videos on YouTube have one; most platforms' posts
	 * have none, and then it is empty. It is not repeated in the text.
	 */
	std::string		title;
	std::string		text;	/* UTF-8 */

	/* Unix time; 0 when it is not known. */
	std::int64_t		created_at = 0;

	/* In the order in which the post shows them. */
	std::vector<media_item>	media;

	/*
	 * The text need not have these addresses. The picture of a preview
	 * is the other page's, and not among the media.
	 */
	std::vector<post_link>	links;

	/*
	 * The post of someone else that this one shares, when there is one
	 * and the platform's module reads it. Its source_url is empty, and
	 * if it shares a post in turn, that is missing. Copies of this post
	 * have the object in common.
	 */
	std::shared_ptr<post>	shared;

	/*
	 * False when a part of the post is or may be missing, and then
	 * what that is, for people.
	 */
	bool			complete = true;
	std::string		missing;
};

struct client_options {
	/*
	 * Requests look like a browser's unless this is set: then they
	 * carry this User-Agent and none of a browser's other headers.
	 * Platforms may serve less to it, or nothing.
	 */
	std::string			user_agent;

	std::chrono::milliseconds	connect_timeout{15000};

	/* For a whole page. */
	std::chrono::milliseconds	page_timeout{30000};

	/* For media: the longest time without a byte. */
	std::chrono::milliseconds	stall_timeout{30000};

	std::uint64_t			max_page_size = 16u << 20;
	std::uint64_t			max_media_size = 1u << 30;

	/*
	 * Facebook, Instagram and Threads have the complete file of a video
	 * in 720 pixels at most, in H.264, which plays everywhere. Larger
	 * ones have picture and sound apart, and are in VP9, which not all
	 * players know, Apple's among them. True takes those where there
	 * are any.
	 */
	bool				largest_video = false;

	/*
	 * Facebook's page of a post in a group names the author without
	 * the user name. True asks for the author's profile as well, which
	 * is one more request for such a post. Not every profile tells, and
	 * then post_author::username stays empty.
	 */
	bool				find_username = false;

	/*
	 * How long to wait before a page is asked for again that came
	 * without the post's data, as Facebook's do now and then.
	 */
	std::chrono::milliseconds	retry_delay{1000};

	/*
	 * The shortest time between two requests for pages of the same
	 * platform, retries and redirects included; calls wait for it. It
	 * holds for this client alone. Media do not count: they come from
	 * other servers.
	 */
	std::chrono::milliseconds	request_interval{0};

	/* The client to send requests with; libcurl without one. */
	std::shared_ptr<http_client>	http;

	/*
	 * Whether and how to use yt-dlp for the platforms that need it. It
	 * sends its requests by itself: of the options above, http and
	 * user_agent do not reach it.
	 */
	ytdlp_options			ytdlp;
};

struct save_options {
	/* Replace files of the same names; otherwise they are an error. */
	bool	overwrite = false;
};

/* The paths of the files that save() made. */
struct saved_files {
	std::vector<std::string>	media;	/* in the post's order */
	std::string			text;	/* empty without a text */

	/* Those of post::shared. */
	std::vector<std::string>	shared_media;
	std::string			shared_text;

	std::string			metadata;
};

/*
 * Used by one thread at a time; several clients work side by side. Its
 * connections stay open for the next call.
 */
class LIBSOCIAL_API client {
public:
	client(void);
	explicit client(client_options options);
	~client(void);

	client(client &&other) noexcept;
	client &operator=(client &&other) noexcept;

	/*
	 * The platform whose post fetch() would look for. Other than the
	 * function of that name, it knows the platforms that this client
	 * has because it may use yt-dlp.
	 */
	platform_id platform_of(const std::string &link) const;

	/*
	 * Fetches the post that a link leads to. Its media are named and
	 * not downloaded. The post is changed only on success; look at
	 * post::complete then.
	 */
	error fetch(const std::string &link, post *out);

	/*
	 * Downloads the media of a post that fetch() returned into a
	 * directory that exists, with the text and the metadata beside
	 * them: docs/design.md section 6, Saving. On failure the directory
	 * is as it was, unless files were being overwritten.
	 */
	error save(const post &p, const std::string &directory,
		   const save_options &options = save_options(),
		   saved_files *out = nullptr);

private:
	struct impl;

	std::unique_ptr<impl>	impl_;
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__LIBSOCIAL__HPP */
