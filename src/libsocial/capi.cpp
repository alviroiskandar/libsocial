// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The C API over the C++ one. No exception may get out of here.
 */
#include <libsocial/capi.hpp>
#include <libsocial/platform/platform.hpp>

#include <new>

using namespace libsocial;

#define SAME(c, cpp) \
	static_assert(static_cast<int>(c) == static_cast<int>(cpp), #c)

SAME(LIBSOCIAL_OK, errc::ok);
SAME(LIBSOCIAL_ERR_INVALID_ARGUMENT, errc::invalid_argument);
SAME(LIBSOCIAL_ERR_INVALID_URL, errc::invalid_url);
SAME(LIBSOCIAL_ERR_UNSUPPORTED_URL, errc::unsupported_url);
SAME(LIBSOCIAL_ERR_LOGIN_REQUIRED, errc::login_required);
SAME(LIBSOCIAL_ERR_UNAVAILABLE, errc::unavailable);
SAME(LIBSOCIAL_ERR_LAYOUT_CHANGED, errc::layout_changed);
SAME(LIBSOCIAL_ERR_RATE_LIMITED, errc::rate_limited);
SAME(LIBSOCIAL_ERR_HTTP_STATUS, errc::http_status);
SAME(LIBSOCIAL_ERR_REFUSED_HOST, errc::refused_host);
SAME(LIBSOCIAL_ERR_NETWORK_FAILED, errc::network_failed);
SAME(LIBSOCIAL_ERR_TLS_FAILED, errc::tls_failed);
SAME(LIBSOCIAL_ERR_TIMED_OUT, errc::timed_out);
SAME(LIBSOCIAL_ERR_TOO_LARGE, errc::too_large);
SAME(LIBSOCIAL_ERR_ALREADY_EXISTS, errc::already_exists);
SAME(LIBSOCIAL_ERR_IO_FAILED, errc::io_failed);
SAME(LIBSOCIAL_ERR_OUT_OF_MEMORY, errc::out_of_memory);
SAME(LIBSOCIAL_ERR_INTERNAL, errc::internal);
SAME(LIBSOCIAL_ERR_PROGRAM_MISSING, errc::program_missing);
SAME(LIBSOCIAL_ERR_PROGRAM_FAILED, errc::program_failed);
SAME(LIBSOCIAL_PLATFORM_FACEBOOK, platform_id::facebook);
SAME(LIBSOCIAL_PLATFORM_INSTAGRAM, platform_id::instagram);
SAME(LIBSOCIAL_PLATFORM_THREADS, platform_id::threads);
SAME(LIBSOCIAL_PLATFORM_X, platform_id::x);
SAME(LIBSOCIAL_PLATFORM_YOUTUBE, platform_id::youtube);
SAME(LIBSOCIAL_HTTP_CURL, http_backend::curl);
SAME(LIBSOCIAL_HTTP_ASIO, http_backend::asio);
SAME(LIBSOCIAL_HTTP_CRNET, http_backend::crnet);
SAME(LIBSOCIAL_MEDIA_PHOTO, media_type::photo);
SAME(LIBSOCIAL_MEDIA_VIDEO, media_type::video);
SAME(LIBSOCIAL_MEDIA_AUDIO, media_type::audio);

/* Runs a call that returns an error, and turns exceptions into one. */
template <typename F>
static int guarded(libsocial_client *c, F call) noexcept
{
	try {
		error e = call();
		const int code = static_cast<int>(e.code());

		if (e && c)
			c->failure = std::move(e);
		return code;
	} catch (const std::bad_alloc &) {
		/* An error without a message needs no memory. */
		if (c)
			c->failure = error(errc::out_of_memory, std::string());
		return LIBSOCIAL_ERR_OUT_OF_MEMORY;
	} catch (...) {
		if (c)
			c->failure = error(errc::internal, std::string());
		return LIBSOCIAL_ERR_INTERNAL;
	}
}

static error missing_argument(void)
{
	return error(errc::invalid_argument, "an argument is NULL");
}

const char *libsocial_strerror(int err)
{
	return errc_description(static_cast<errc>(err));
}

const char *libsocial_platform_name(int platform)
{
	return platform_name(static_cast<platform_id>(platform));
}

int libsocial_platform_of(const char *link)
{
	int out = LIBSOCIAL_PLATFORM_UNKNOWN;

	guarded(nullptr, [&]() {
		if (link)
			out = static_cast<int>(platform_of(link));
		return error();
	});
	return out;
}

int libsocial_client_platform_of(const struct libsocial_client *client,
				 const char *link)
{
	int out = LIBSOCIAL_PLATFORM_UNKNOWN;

	guarded(nullptr, [&]() {
		if (link)
			out = static_cast<int>(platform_of(
				link, client->options.ytdlp.enabled));
		return error();
	});
	return out;
}

int libsocial_client_new(struct libsocial_client **client)
{
	return guarded(nullptr, [&]() {
		if (!client)
			return missing_argument();
		*client = nullptr;
		*client = new libsocial_client();
		return error();
	});
}

void libsocial_client_free(struct libsocial_client *client)
{
	delete client;
}

int libsocial_client_set_user_agent(struct libsocial_client *client,
				    const char *user_agent)
{
	return guarded(client, [&]() {
		client->options.user_agent = user_agent ? user_agent : "";
		client->client.reset();
		return error();
	});
}

int libsocial_client_set_max_media_size(struct libsocial_client *client,
					uint64_t size)
{
	return guarded(client, [&]() {
		client->options.max_media_size = size;
		client->client.reset();
		return error();
	});
}

int libsocial_client_set_largest_video(struct libsocial_client *client,
				       int largest)
{
	return guarded(client, [&]() {
		client->options.largest_video = largest != 0;
		client->client.reset();
		return error();
	});
}

int libsocial_client_set_find_username(struct libsocial_client *client,
				       int find)
{
	return guarded(client, [&]() {
		client->options.find_username = find != 0;
		client->client.reset();
		return error();
	});
}

int libsocial_client_set_request_interval(struct libsocial_client *client,
					  unsigned int milliseconds)
{
	return guarded(client, [&]() {
		client->options.request_interval =
			std::chrono::milliseconds(milliseconds);
		client->client.reset();
		return error();
	});
}

int libsocial_has_http_backend(int backend)
{
	return has_http_backend(static_cast<http_backend>(backend));
}

int libsocial_client_set_http_backend(struct libsocial_client *client,
				      int backend)
{
	return guarded(client, [&]() {
		const http_backend b = static_cast<http_backend>(backend);

		if (!has_http_backend(b))
			return error(errc::invalid_argument, "libsocial was "
				     "built without this HTTP client");

		std::shared_ptr<http_client> http = make_http_client(b);

		if (!http)
			return error(errc::internal,
				     "the HTTP client cannot be set up");
		client->options.http = std::move(http);
		client->client.reset();
		return error();
	});
}

int libsocial_has_ytdlp(void)
{
	return has_ytdlp();
}

template <typename F>
static int set_ytdlp(libsocial_client *c, F change) noexcept
{
	return guarded(c, [&]() {
		change(&c->options.ytdlp);
		c->client.reset();
		return error();
	});
}

int libsocial_client_set_ytdlp(struct libsocial_client *client, int enable)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->enabled = enable != 0;
	});
}

int libsocial_client_set_ytdlp_path(struct libsocial_client *client,
				    const char *path)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->path = path ? path : ytdlp_options().path;
	});
}

int libsocial_client_set_ytdlp_format(struct libsocial_client *client,
				      const char *format)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->format = format ? format : "";
	});
}

int libsocial_client_set_ytdlp_cookies(struct libsocial_client *client,
				       const char *file)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->cookies = file ? file : "";
	});
}

int libsocial_client_set_ytdlp_proxy(struct libsocial_client *client,
				     const char *url)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->proxy = url ? url : "";
	});
}

int libsocial_client_set_ytdlp_js_runtime(struct libsocial_client *client,
					  const char *runtime)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->js_runtime = runtime ? runtime : "";
	});
}

int libsocial_client_set_ytdlp_ffmpeg(struct libsocial_client *client,
				      const char *path)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->ffmpeg = path ? path : "";
	});
}

int libsocial_client_set_ytdlp_cache_directory(struct libsocial_client *client,
					       const char *directory)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->cache_directory = directory ? directory : "";
	});
}

int libsocial_client_add_ytdlp_argument(struct libsocial_client *client,
					const char *argument)
{
	if (!argument)
		return guarded(client, missing_argument);
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->arguments.push_back(argument);
	});
}

int libsocial_client_clear_ytdlp_arguments(struct libsocial_client *client)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->arguments.clear();
	});
}

int libsocial_client_set_ytdlp_env(struct libsocial_client *client,
				   const char *name, const char *value)
{
	if (!name)
		return guarded(client, missing_argument);
	return set_ytdlp(client, [&](ytdlp_options *o) {
		if (value) {
			o->environment[name] = value;
		} else {
			o->unset_environment.push_back(name);
			o->environment.erase(name);
		}
	});
}

int libsocial_client_set_ytdlp_inherit_env(struct libsocial_client *client,
					   int inherit)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->inherit_environment = inherit != 0;
	});
}

int libsocial_client_set_ytdlp_use_config(struct libsocial_client *client,
					  int use)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->use_config = use != 0;
	});
}

int libsocial_client_set_ytdlp_timeout(struct libsocial_client *client,
				       unsigned int milliseconds)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->timeout = std::chrono::milliseconds(milliseconds);
	});
}

int libsocial_client_set_ytdlp_log(struct libsocial_client *client,
				   void (*log)(void *arg, const char *line),
				   void *arg)
{
	return set_ytdlp(client, [&](ytdlp_options *o) {
		o->log = nullptr;
		if (log)
			o->log = [log, arg](const std::string &line) {
				log(arg, line.c_str());
			};
	});
}

int libsocial_ytdlp_version(struct libsocial_client *client,
			    const char **version)
{
	return guarded(client, [&]() {
		if (!version)
			return missing_argument();
		*version = "";
		client->ytdlp_version.clear();
		if (error e = ytdlp_version(client->options.ytdlp,
					    &client->ytdlp_version))
			return e;
		*version = client->ytdlp_version.c_str();
		return error();
	});
}

int libsocial_ytdlp_run(struct libsocial_client *client,
			const char *const *arguments,
			struct libsocial_ytdlp_result **result)
{
	return guarded(client, [&]() {
		auto out = std::make_unique<libsocial_ytdlp_result>();
		std::vector<std::string> all;

		if (result)
			*result = nullptr;
		if (!arguments)
			return missing_argument();
		for (; *arguments; arguments++)
			all.push_back(*arguments);

		error e = run_ytdlp(client->options.ytdlp, all, &out->r);

		/* Without a status it was not run to its end. */
		if (result && (!e || out->r.status >= 0))
			*result = out.release();
		return e;
	});
}

void libsocial_ytdlp_result_free(struct libsocial_ytdlp_result *result)
{
	delete result;
}

int libsocial_ytdlp_result_status(const struct libsocial_ytdlp_result *result)
{
	return result->r.status;
}

const char *libsocial_ytdlp_result_output(
	const struct libsocial_ytdlp_result *result, size_t *size)
{
	if (size)
		*size = result->r.output.size();
	return result->r.output.c_str();
}

const char *libsocial_ytdlp_result_errors(
	const struct libsocial_ytdlp_result *result)
{
	return result->r.errors.c_str();
}

const char *libsocial_client_error(const struct libsocial_client *client)
{
	const error &e = client->failure;

	return e && e.message().empty() ? errc_description(e.code()) :
		e.message().c_str();
}

int64_t libsocial_client_retry_after(const struct libsocial_client *client)
{
	return client->failure.retry_after().count();
}

static client &get(libsocial_client *c)
{
	if (!c->client)
		c->client = std::make_unique<client>(c->options);
	return *c->client;
}

int libsocial_fetch(struct libsocial_client *client, const char *link,
		    struct libsocial_post **post)
{
	return guarded(client, [&]() {
		if (!link || !post)
			return missing_argument();
		*post = nullptr;

		auto out = std::make_unique<libsocial_post>();

		if (error e = get(client).fetch(link, &out->p))
			return e;
		if (out->p.shared) {
			out->shared = std::make_unique<libsocial_post>();
			out->shared->p = *out->p.shared;
		}
		*post = out.release();
		return error();
	});
}

void libsocial_post_free(struct libsocial_post *post)
{
	delete post;
}

int libsocial_post_platform(const struct libsocial_post *post)
{
	return static_cast<int>(post->p.platform);
}

const char *libsocial_post_id(const struct libsocial_post *post)
{
	return post->p.id.c_str();
}

const char *libsocial_post_url(const struct libsocial_post *post)
{
	return post->p.url.c_str();
}

const char *libsocial_post_source_url(const struct libsocial_post *post)
{
	return post->p.source_url.c_str();
}

const char *libsocial_post_title(const struct libsocial_post *post)
{
	return post->p.title.c_str();
}

const char *libsocial_post_text(const struct libsocial_post *post)
{
	return post->p.text.c_str();
}

int64_t libsocial_post_created_at(const struct libsocial_post *post)
{
	return post->p.created_at;
}

const char *libsocial_post_author_id(const struct libsocial_post *post)
{
	return post->p.author.id.c_str();
}

const char *libsocial_post_author_username(const struct libsocial_post *post)
{
	return post->p.author.username.c_str();
}

const char *libsocial_post_author_name(const struct libsocial_post *post)
{
	return post->p.author.name.c_str();
}

const char *libsocial_post_author_url(const struct libsocial_post *post)
{
	return post->p.author.url.c_str();
}

int libsocial_post_is_complete(const struct libsocial_post *post)
{
	return post->p.complete;
}

const char *libsocial_post_missing(const struct libsocial_post *post)
{
	return post->p.missing.c_str();
}

size_t libsocial_post_media_count(const struct libsocial_post *post)
{
	return post->p.media.size();
}

static const media_item *item(const libsocial_post *post, size_t index)
{
	return index < post->p.media.size() ? &post->p.media[index] : nullptr;
}

int libsocial_post_media_type(const struct libsocial_post *post, size_t index)
{
	const media_item *m = item(post, index);

	return m ? static_cast<int>(m->type) : LIBSOCIAL_MEDIA_NONE;
}

const char *libsocial_post_media_id(const struct libsocial_post *post,
				    size_t index)
{
	const media_item *m = item(post, index);

	return m ? m->id.c_str() : "";
}

const char *libsocial_post_media_url(const struct libsocial_post *post,
				     size_t index)
{
	const media_item *m = item(post, index);

	return m ? m->url.c_str() : "";
}

const char *libsocial_post_media_sound_url(const struct libsocial_post *post,
					   size_t index)
{
	const media_item *m = item(post, index);

	return m ? m->sound_url.c_str() : "";
}

int libsocial_post_media_width(const struct libsocial_post *post, size_t index)
{
	const media_item *m = item(post, index);

	return m ? m->width : 0;
}

int libsocial_post_media_height(const struct libsocial_post *post,
				size_t index)
{
	const media_item *m = item(post, index);

	return m ? m->height : 0;
}

const char *libsocial_post_media_description(const struct libsocial_post *post,
					     size_t index)
{
	const media_item *m = item(post, index);

	return m ? m->description.c_str() : "";
}

size_t libsocial_post_link_count(const struct libsocial_post *post)
{
	return post->p.links.size();
}

const char *libsocial_post_link_url(const struct libsocial_post *post,
				    size_t index)
{
	return index < post->p.links.size() ?
		post->p.links[index].url.c_str() : "";
}

const char *libsocial_post_link_title(const struct libsocial_post *post,
				      size_t index)
{
	return index < post->p.links.size() ?
		post->p.links[index].title.c_str() : "";
}

const struct libsocial_post *libsocial_post_shared(
	const struct libsocial_post *post)
{
	return post->shared.get();
}

int libsocial_save(struct libsocial_client *client,
		   const struct libsocial_post *post, const char *directory,
		   unsigned int flags, struct libsocial_files **files)
{
	return guarded(client, [&]() {
		std::unique_ptr<libsocial_files> list;
		save_options options;
		saved_files saved;

		if (files)
			*files = nullptr;
		if (!post || !directory)
			return missing_argument();
		if (flags & ~LIBSOCIAL_SAVE_OVERWRITE)
			return error(errc::invalid_argument, "unknown flags");
		options.overwrite = flags & LIBSOCIAL_SAVE_OVERWRITE;
		if (files) {
			/* Before saving, so that nothing fails after it. */
			list = std::make_unique<libsocial_files>();
			list->paths.reserve(post->p.media.size() + 3 +
					    (post->p.shared ?
					     post->p.shared->media.size() : 0));
		}
		if (error e = get(client).save(post->p, directory, options,
					       &saved))
			return e;
		if (files) {
			for (std::string &path : saved.media)
				list->paths.push_back(std::move(path));
			if (!saved.text.empty())
				list->paths.push_back(std::move(saved.text));
			for (std::string &path : saved.shared_media)
				list->paths.push_back(std::move(path));
			if (!saved.shared_text.empty())
				list->paths.push_back(
					std::move(saved.shared_text));
			list->paths.push_back(std::move(saved.metadata));
			*files = list.release();
		}
		return error();
	});
}

void libsocial_files_free(struct libsocial_files *files)
{
	delete files;
}

size_t libsocial_files_count(const struct libsocial_files *files)
{
	return files->paths.size();
}

const char *libsocial_files_path(const struct libsocial_files *files,
				 size_t index)
{
	return index < files->paths.size() ? files->paths[index].c_str() : "";
}
