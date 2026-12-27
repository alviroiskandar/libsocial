/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * libsocial for C: fetch a social media post by its link, and save it.
 * Every function has a manual page; libsocial(3) is where to start.
 *
 * Functions that return an int return 0 (LIBSOCIAL_OK) or a
 * LIBSOCIAL_ERR_* code. Strings are UTF-8, and belong to the object they
 * were asked of. Pointers to objects must not be NULL, except where a
 * function frees one.
 */
#ifndef LIBSOCIAL__LIBSOCIAL__H
#define LIBSOCIAL__LIBSOCIAL__H

#include <libsocial/export.h>
#include <libsocial/version.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* These numbers never change; later versions may add more. */
enum libsocial_error {
	LIBSOCIAL_OK			= 0,
	LIBSOCIAL_ERR_INVALID_ARGUMENT	= 1,
	LIBSOCIAL_ERR_INVALID_URL	= 2,
	LIBSOCIAL_ERR_UNSUPPORTED_URL	= 3,
	LIBSOCIAL_ERR_LOGIN_REQUIRED	= 4,
	LIBSOCIAL_ERR_UNAVAILABLE	= 5,
	LIBSOCIAL_ERR_LAYOUT_CHANGED	= 6,
	LIBSOCIAL_ERR_RATE_LIMITED	= 7,
	LIBSOCIAL_ERR_HTTP_STATUS	= 8,
	LIBSOCIAL_ERR_REFUSED_HOST	= 9,
	LIBSOCIAL_ERR_NETWORK_FAILED	= 10,
	LIBSOCIAL_ERR_TLS_FAILED	= 11,
	LIBSOCIAL_ERR_TIMED_OUT		= 12,
	LIBSOCIAL_ERR_TOO_LARGE		= 13,
	LIBSOCIAL_ERR_ALREADY_EXISTS	= 14,
	LIBSOCIAL_ERR_IO_FAILED		= 15,
	LIBSOCIAL_ERR_OUT_OF_MEMORY	= 16,
	LIBSOCIAL_ERR_INTERNAL		= 17,
	LIBSOCIAL_ERR_PROGRAM_MISSING	= 18,
	LIBSOCIAL_ERR_PROGRAM_FAILED	= 19,
};

/* What a code means, in a few words. */
LIBSOCIAL_API const char *libsocial_strerror(int err);

enum libsocial_platform {
	LIBSOCIAL_PLATFORM_UNKNOWN	= 0,
	LIBSOCIAL_PLATFORM_FACEBOOK	= 1,
	LIBSOCIAL_PLATFORM_INSTAGRAM	= 2,
	LIBSOCIAL_PLATFORM_THREADS	= 3,
	LIBSOCIAL_PLATFORM_X		= 4,
	LIBSOCIAL_PLATFORM_YOUTUBE	= 5,	/* only with yt-dlp */
};

/* "facebook"; "unknown" for a number that is none. */
LIBSOCIAL_API const char *libsocial_platform_name(int platform);

/*
 * The platform of a link to a post, without sending a request. It does not
 * know those that need yt-dlp; libsocial_client_platform_of() does.
 */
LIBSOCIAL_API int libsocial_platform_of(const char *link);

/*
 * A client is used by one thread at a time; several work side by side.
 */
struct libsocial_client;

LIBSOCIAL_API int libsocial_client_new(struct libsocial_client **client);
LIBSOCIAL_API void libsocial_client_free(struct libsocial_client *client);

/* NULL for the default, headers like a browser's. */
LIBSOCIAL_API int libsocial_client_set_user_agent(
	struct libsocial_client *client, const char *user_agent);

/* In bytes, for each photo or video. */
LIBSOCIAL_API int libsocial_client_set_max_media_size(
	struct libsocial_client *client, uint64_t size);

/*
 * Not 0 for videos in more than 720 pixels where a platform has them only
 * in a form that not all players know. The default is 0.
 */
LIBSOCIAL_API int libsocial_client_set_largest_video(
	struct libsocial_client *client, int largest);

/*
 * Not 0 to ask for the user name of an author on Facebook, with one more
 * request, when the post's page leaves it out. The default is 0.
 */
LIBSOCIAL_API int libsocial_client_set_find_username(
	struct libsocial_client *client, int find);

/*
 * The shortest time in milliseconds between two requests for pages of the
 * same platform, for which calls wait. The default is 0.
 */
LIBSOCIAL_API int libsocial_client_set_request_interval(
	struct libsocial_client *client, unsigned int milliseconds);

enum libsocial_http_backend {
	LIBSOCIAL_HTTP_CURL	= 1,
	LIBSOCIAL_HTTP_ASIO	= 2,
	LIBSOCIAL_HTTP_CRNET	= 3,
};

/*
 * Not 0 when the library was built with that HTTP client. It always has
 * LIBSOCIAL_HTTP_CURL.
 */
LIBSOCIAL_API int libsocial_has_http_backend(int backend);

/*
 * What sends the client's requests, LIBSOCIAL_HTTP_CURL by default. Fails
 * with LIBSOCIAL_ERR_INVALID_ARGUMENT for one that the library lacks.
 */
LIBSOCIAL_API int libsocial_client_set_http_backend(
	struct libsocial_client *client, int backend);

/* The platform of a link that this client would fetch a post from. */
LIBSOCIAL_API int libsocial_client_platform_of(
	const struct libsocial_client *client, const char *link);

/* The message of the client's last call that failed, or "". */
LIBSOCIAL_API const char *libsocial_client_error(
	const struct libsocial_client *client);

/*
 * How many seconds the platform asked to wait when that call failed, or 0
 * when it did not say.
 */
LIBSOCIAL_API int64_t libsocial_client_retry_after(
	const struct libsocial_client *client);

/* Not 0 when the library was built with support for yt-dlp. */
LIBSOCIAL_API int libsocial_has_ytdlp(void);

/*
 * Not 0 to let the client run the program yt-dlp, which some platforms
 * need. The default is 0: then it starts no program.
 */
LIBSOCIAL_API int libsocial_client_set_ytdlp(struct libsocial_client *client,
					     int enable);

/* A path, or a name to look for in PATH. NULL for the default, "yt-dlp". */
LIBSOCIAL_API int libsocial_client_set_ytdlp_path(
	struct libsocial_client *client, const char *path);

/*
 * Any option of yt-dlp, one word per call. They come after the options that
 * the functions here set. Nothing that comes from someone else may get in
 * here: yt-dlp can be told to run other programs.
 */
LIBSOCIAL_API int libsocial_client_add_ytdlp_argument(
	struct libsocial_client *client, const char *argument);
LIBSOCIAL_API int libsocial_client_clear_ytdlp_arguments(
	struct libsocial_client *client);

/*
 * A variable of yt-dlp's environment; NULL as the value removes it. The
 * others are those of the calling program, unless "inherit" is 0.
 */
LIBSOCIAL_API int libsocial_client_set_ytdlp_env(
	struct libsocial_client *client, const char *name, const char *value);
LIBSOCIAL_API int libsocial_client_set_ytdlp_inherit_env(
	struct libsocial_client *client, int inherit);

/*
 * The options --format, --cookies, --proxy, --js-runtimes,
 * --ffmpeg-location and --cache-dir. NULL leaves the option out. The proxy
 * reaches yt-dlp in its environment, where others cannot see a password.
 */
LIBSOCIAL_API int libsocial_client_set_ytdlp_format(
	struct libsocial_client *client, const char *format);
LIBSOCIAL_API int libsocial_client_set_ytdlp_cookies(
	struct libsocial_client *client, const char *file);
LIBSOCIAL_API int libsocial_client_set_ytdlp_proxy(
	struct libsocial_client *client, const char *url);
LIBSOCIAL_API int libsocial_client_set_ytdlp_js_runtime(
	struct libsocial_client *client, const char *runtime);
LIBSOCIAL_API int libsocial_client_set_ytdlp_ffmpeg(
	struct libsocial_client *client, const char *path);
LIBSOCIAL_API int libsocial_client_set_ytdlp_cache_directory(
	struct libsocial_client *client, const char *directory);

/* Not 0 to read yt-dlp's configuration files too. The default is 0. */
LIBSOCIAL_API int libsocial_client_set_ytdlp_use_config(
	struct libsocial_client *client, int use);

/*
 * How long yt-dlp may take, 0 for no limit; while a post is saved, the
 * longest time in which no file grows. The default is 120000.
 */
LIBSOCIAL_API int libsocial_client_set_ytdlp_timeout(
	struct libsocial_client *client, unsigned int milliseconds);

/*
 * Gets every line that yt-dlp writes to its standard error, with "arg",
 * during the call that runs it. NULL for none.
 */
LIBSOCIAL_API int libsocial_client_set_ytdlp_log(
	struct libsocial_client *client,
	void (*log)(void *arg, const char *line), void *arg);

/*
 * The version of yt-dlp, which belongs to the client and is valid until the
 * next call of this function. A way to find out whether it can be run.
 */
LIBSOCIAL_API int libsocial_ytdlp_version(struct libsocial_client *client,
					  const char **version);

struct libsocial_ytdlp_result;

/*
 * Runs yt-dlp with these arguments, which end with NULL, after those of the
 * client, whether the client may use it or not. When yt-dlp reports a
 * failure, that is the error. *result is not NULL if it ran, also then, and
 * is to be freed; "result" itself may be NULL.
 */
LIBSOCIAL_API int libsocial_ytdlp_run(struct libsocial_client *client,
				      const char *const *arguments,
				      struct libsocial_ytdlp_result **result);
LIBSOCIAL_API void libsocial_ytdlp_result_free(
	struct libsocial_ytdlp_result *result);

/* What yt-dlp exited with; -1 when the program ignores SIGCHLD. */
LIBSOCIAL_API int libsocial_ytdlp_result_status(
	const struct libsocial_ytdlp_result *result);

/* "size" gets the number of bytes, unless it is NULL. */
LIBSOCIAL_API const char *libsocial_ytdlp_result_output(
	const struct libsocial_ytdlp_result *result, size_t *size);
LIBSOCIAL_API const char *libsocial_ytdlp_result_errors(
	const struct libsocial_ytdlp_result *result);

struct libsocial_post;

/* On success *post is to be freed with libsocial_post_free(). */
LIBSOCIAL_API int libsocial_fetch(struct libsocial_client *client,
				  const char *link,
				  struct libsocial_post **post);
LIBSOCIAL_API void libsocial_post_free(struct libsocial_post *post);

LIBSOCIAL_API int libsocial_post_platform(const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_id(const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_url(const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_source_url(
	const struct libsocial_post *post);
/* "" for a post without one, as those of most platforms are. */
LIBSOCIAL_API const char *libsocial_post_title(
	const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_text(
	const struct libsocial_post *post);

/* Unix time; 0 when it is not known. */
LIBSOCIAL_API int64_t libsocial_post_created_at(
	const struct libsocial_post *post);

/* Each is "" when it is not known. */
LIBSOCIAL_API const char *libsocial_post_author_id(
	const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_author_username(
	const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_author_name(
	const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_author_url(
	const struct libsocial_post *post);

/* 0 when a part of the post is or may be missing; then what that is. */
LIBSOCIAL_API int libsocial_post_is_complete(
	const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_missing(
	const struct libsocial_post *post);

enum libsocial_media_type {
	LIBSOCIAL_MEDIA_NONE	= 0,
	LIBSOCIAL_MEDIA_PHOTO	= 1,
	LIBSOCIAL_MEDIA_VIDEO	= 2,
	LIBSOCIAL_MEDIA_AUDIO	= 3,	/* only when it was asked for */
};

/*
 * The media are counted from 0. For an index past the last one, these
 * return LIBSOCIAL_MEDIA_NONE, 0 and "".
 */
LIBSOCIAL_API size_t libsocial_post_media_count(
	const struct libsocial_post *post);
LIBSOCIAL_API int libsocial_post_media_type(const struct libsocial_post *post,
					    size_t index);
LIBSOCIAL_API const char *libsocial_post_media_id(
	const struct libsocial_post *post, size_t index);
LIBSOCIAL_API const char *libsocial_post_media_url(
	const struct libsocial_post *post, size_t index);
/* That of its sound, if a video has it in a file of its own, or "". */
LIBSOCIAL_API const char *libsocial_post_media_sound_url(
	const struct libsocial_post *post, size_t index);
LIBSOCIAL_API int libsocial_post_media_width(
	const struct libsocial_post *post, size_t index);
LIBSOCIAL_API int libsocial_post_media_height(
	const struct libsocial_post *post, size_t index);
LIBSOCIAL_API const char *libsocial_post_media_description(
	const struct libsocial_post *post, size_t index);

/*
 * The pages elsewhere that the post shows a preview of, counted from 0.
 * For an index past the last one, these return "".
 */
LIBSOCIAL_API size_t libsocial_post_link_count(
	const struct libsocial_post *post);
LIBSOCIAL_API const char *libsocial_post_link_url(
	const struct libsocial_post *post, size_t index);
LIBSOCIAL_API const char *libsocial_post_link_title(
	const struct libsocial_post *post, size_t index);

/*
 * The post of someone else that this one shares, or NULL. It belongs to
 * "post" and is not to be freed.
 */
LIBSOCIAL_API const struct libsocial_post *libsocial_post_shared(
	const struct libsocial_post *post);

/* For the flags of libsocial_save(). */
#define LIBSOCIAL_SAVE_OVERWRITE	(1u << 0)

struct libsocial_files;

/*
 * Saves the post into a directory that exists. "files" may be NULL;
 * otherwise *files is to be freed with libsocial_files_free().
 */
LIBSOCIAL_API int libsocial_save(struct libsocial_client *client,
				 const struct libsocial_post *post,
				 const char *directory, unsigned int flags,
				 struct libsocial_files **files);
LIBSOCIAL_API void libsocial_files_free(struct libsocial_files *files);

/*
 * The media in their order, then the text if there is any, the same of the
 * post that it shares, and last the metadata.
 */
LIBSOCIAL_API size_t libsocial_files_count(
	const struct libsocial_files *files);
LIBSOCIAL_API const char *libsocial_files_path(
	const struct libsocial_files *files, size_t index);

#ifdef __cplusplus
}
#endif

#endif /* #ifndef LIBSOCIAL__LIBSOCIAL__H */
