// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/platform.hpp>
#include <libsocial/save.hpp>

namespace libsocial {

struct client::impl {
	client_options	options;
	platform_states	states;

	/* Makes the libcurl client when it is first needed. */
	error prepare(void)
	{
		if (!options.http)
			options.http = make_curl_http_client();
		if (!options.http)
			return error(errc::internal,
				     "libcurl cannot be set up");
		return error();
	}
};

client::client(void) : client(client_options()) {}

client::client(client_options options) :
	impl_(new impl{ std::move(options), {} })
{
}

client::~client(void) = default;
client::client(client &&other) noexcept = default;
client &client::operator=(client &&other) noexcept = default;

static fetch_limits limits_of(const client_options &o)
{
	fetch_limits l;

	l.connect_timeout = o.connect_timeout;
	l.page_timeout = o.page_timeout;
	l.stall_timeout = o.stall_timeout;
	l.max_page_size = o.max_page_size;
	l.max_media_size = o.max_media_size;
	l.request_interval = o.request_interval;
	return l;
}

/* A program that names itself sends nothing else. */
static std::vector<http_header> headers_of(const platform_module &m,
					   const client_options &o)
{
	if (o.user_agent.empty())
		return m.headers();
	return {{ "User-Agent", o.user_agent }};
}

error fetch_post(const platform_table &table, http_client &http,
		 const client_options &options, const std::string &link,
		 post *out, platform_states *states)
{
	platform_states none;
	post p;
	url u;

	if (!url::parse(link, &u) || !u.upgrade())
		return error(errc::invalid_url,
			     "not a valid http or https URL: " + link);

	const platform_module *m = find_platform(table, u);

	if (!m)
		return error(errc::unsupported_url,
			     "not a link to a post of a supported platform: " +
			     link);

	if (m->needs_ytdlp() && !options.ytdlp.enabled)
		return error(errc::unsupported_url, std::string(m->name()) +
			     " needs yt-dlp, which this client may not use: " +
			     link);

	platform_state &state = (states ? *states : none)[m->id()];
	fetcher f(http, limits_of(options), &state.pacer);
	const std::vector<http_header> headers = headers_of(*m, options);

	if (error e = m->fetch({ f, headers, options, state }, u, &p))
		return e;
	p.platform = m->id();
	p.source_url = link;
	if (p.shared)
		p.shared->platform = m->id();
	*out = std::move(p);
	return error();
}

platform_id client::platform_of(const std::string &link) const
{
	return libsocial::platform_of(link, impl_->options.ytdlp.enabled);
}

error client::fetch(const std::string &link, post *out)
{
	if (!out)
		return error(errc::invalid_argument, "no post to fill");
	if (error e = impl_->prepare())
		return e;
	return fetch_post(all_platforms(), *impl_->options.http,
			  impl_->options, link, out, &impl_->states);
}

error client::save(const post &p, const std::string &directory,
		   const save_options &options, saved_files *out)
{
	const platform_module *m = find_platform(all_platforms(), p.platform);

	if (!m)
		return error(errc::invalid_argument,
			     "not a post that fetch() returned");
	if (m->needs_ytdlp() && !impl_->options.ytdlp.enabled)
		return error(errc::invalid_argument, std::string(m->name()) +
			     " needs yt-dlp, which this client may not use");
	if (error e = impl_->prepare())
		return e;

	const std::vector<http_header> headers = headers_of(*m,
							    impl_->options);
	platform_state &state = impl_->states[m->id()];
	fetcher f(*impl_->options.http, limits_of(impl_->options),
		  &state.pacer);

	return save_post(*m, { f, headers, impl_->options, state }, p,
			 directory, options, out);
}

} /* namespace libsocial */
