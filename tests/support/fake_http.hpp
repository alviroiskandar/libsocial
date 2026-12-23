// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * An HTTP client that answers from memory and remembers what it was
 * asked.
 */
#ifndef LIBSOCIAL__TESTS__FAKE_HTTP__HPP
#define LIBSOCIAL__TESTS__FAKE_HTTP__HPP

#include <libsocial/http.hpp>

#include <map>
#include <string>
#include <utility>
#include <vector>

struct fake_answer {
	int					status = 200;
	std::string				body;
	std::vector<libsocial::http_header>	headers;
	libsocial::error			failure;
};

class fake_http : public libsocial::http_client {
public:
	/*
	 * What a URL answers. Several calls for one URL queue up; the
	 * last answer is given again and again.
	 */
	void on(const std::string &url, fake_answer a)
	{
		answers_[url].push_back(std::move(a));
	}

	void redirect(const std::string &url, const std::string &to)
	{
		on(url, { 302, "a redirect's body", {{"location", to}}, {} });
	}

	libsocial::error send(const libsocial::http_request &req,
			      libsocial::http_sink &body,
			      libsocial::http_response *res) override
	{
		requests.push_back(req);

		auto found = answers_.find(req.url);

		if (found == answers_.end())
			return libsocial::error(
				libsocial::errc::internal,
				"the test has no answer for " + req.url);

		std::vector<fake_answer> &queue = found->second;
		const fake_answer a = queue.front();

		if (queue.size() > 1)
			queue.erase(queue.begin());
		res->status = a.status;
		res->headers = a.headers;
		/* In pieces, as from a network. */
		for (std::size_t at = 0; at < a.body.size(); at += 1000) {
			const std::size_t n =
				std::min<std::size_t>(1000, a.body.size() - at);

			if (libsocial::error e = body.write(&a.body[at], n))
				return e;
		}
		return a.failure;
	}

	std::vector<std::string> urls(void) const
	{
		std::vector<std::string> out;

		for (const auto &r : requests)
			out.push_back(r.url);
		return out;
	}

	std::vector<libsocial::http_request> requests;

private:
	std::map<std::string, std::vector<fake_answer>> answers_;
};

#endif /* #ifndef LIBSOCIAL__TESTS__FAKE_HTTP__HPP */
