// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The C API over the C++ one. No exception may get out of here.
 */
#include <libsocial/capi.hpp>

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
