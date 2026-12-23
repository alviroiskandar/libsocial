// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/http/fetcher.hpp>

#include "../support/fake_http.hpp"

#include <gtest/gtest.h>

#include <ctime>

using namespace libsocial;

class fetcher_test : public testing::Test {
protected:
	error get(const std::string &address)
	{
		fetcher f(http, limits);
		url u;

		EXPECT_TRUE(url::parse(address, &u));
		return f.get_page(u, headers, check, &got);
	}

	error download(const std::string &address)
	{
		struct : http_sink {
			std::string *to;

			error write(const char *data, std::size_t n) override
			{
				to->append(data, n);
				return error();
			}
		} sink;
		fetcher f(http, limits);
		http_response res;
		url u;

		got.body.clear();
		sink.to = &got.body;
		EXPECT_TRUE(url::parse(address, &u));
		return f.download(u, headers, check, sink, &res);
	}

	fake_http			http;
	fetch_limits			limits;
	std::vector<http_header>	headers;
	page				got;
	url_check check = [](const url &u) {
		return u.host_within("good.example") ? error() :
			error(errc::refused_host, u.host());
	};
};

TEST_F(fetcher_test, gets_a_page)
{
	headers = {{"User-Agent", "test"}};
	http.on("https://good.example/", { 200, "hello", {}, {} });
	EXPECT_FALSE(get("https://good.example/"));
	EXPECT_EQ(got.body, "hello");
	ASSERT_EQ(http.requests.size(), 1u);
	EXPECT_EQ(http.requests[0].headers[0].value, "test");
	EXPECT_EQ(http.requests[0].total_timeout, limits.page_timeout);
}

TEST_F(fetcher_test, follows_redirects)
{
	headers = {{"User-Agent", "test"}};
	http.redirect("https://good.example/a/1", "2?x=1");
	http.redirect("https://good.example/a/2?x=1", "//www.good.example/3");
	http.on("https://www.good.example/3", { 200, "there", {}, {} });
	EXPECT_FALSE(get("https://good.example/a/1"));
	EXPECT_EQ(got.body, "there");
	EXPECT_EQ(got.address.str(), "https://www.good.example/3");
	ASSERT_EQ(http.requests.size(), 3u);
	EXPECT_EQ(http.requests[2].headers.size(), 1u);
}

TEST_F(fetcher_test, asks_no_host_that_is_refused)
{
	EXPECT_EQ(get("https://evil.example/").code(), errc::refused_host);
	EXPECT_TRUE(http.requests.empty());

	http.redirect("https://good.example/", "https://169.254.169.254/");
	EXPECT_EQ(get("https://good.example/").code(), errc::refused_host);
	EXPECT_EQ(http.requests.size(), 1u);
}

TEST_F(fetcher_test, asks_nothing_without_tls)
{
	EXPECT_EQ(get("http://good.example/").code(), errc::refused_host);
	EXPECT_TRUE(http.requests.empty());

	http.redirect("https://good.example/", "http://good.example/");
	EXPECT_EQ(get("https://good.example/").code(), errc::refused_host);
	EXPECT_EQ(http.requests.size(), 1u);
}

TEST_F(fetcher_test, gives_up_on_a_loop)
{
	http.redirect("https://good.example/", "/");
	EXPECT_EQ(get("https://good.example/").code(), errc::network_failed);
	EXPECT_EQ(http.requests.size(), 9u);
}

TEST_F(fetcher_test, refuses_a_redirect_to_nonsense)
{
	http.redirect("https://good.example/", "https://a b/");
	EXPECT_EQ(get("https://good.example/").code(), errc::layout_changed);
}

TEST_F(fetcher_test, bounds_the_size)
{
	const std::string big(5000, 'x');

	limits.max_page_size = 4999;
	http.on("https://good.example/", { 200, big, {}, {} });
	EXPECT_EQ(get("https://good.example/").code(), errc::too_large);
	EXPECT_LE(got.body.size(), 4999u);

	http.on("https://good.example/told",
		{ 200, big, {{"content-length", "5000"}}, {} });
	EXPECT_EQ(get("https://good.example/told").code(), errc::too_large);
	EXPECT_EQ(got.body, "");

	limits.max_page_size = 5000;
	EXPECT_FALSE(get("https://good.example/"));
	EXPECT_EQ(got.body.size(), 5000u);

	limits.max_media_size = 4999;
	EXPECT_EQ(download("https://good.example/").code(), errc::too_large);
	http.on("https://good.example/liar",
		{ 200, big, {{"content-length", "99999999999999999999999"}},
		  {} });
	EXPECT_EQ(download("https://good.example/liar").code(),
		  errc::too_large);
}

TEST_F(fetcher_test, turns_statuses_into_errors)
{
	const std::string at = "https://good.example/";

	http.on(at + "404", { 404, "no", {}, {} });
	http.on(at + "410", { 410, "no", {}, {} });
	http.on(at + "429", { 429, "no", {}, {} });
	http.on(at + "500", { 500, "no", {}, {} });
	http.on(at + "304", { 304, "no", {}, {} });
	EXPECT_EQ(get(at + "404").code(), errc::unavailable);
	EXPECT_EQ(get(at + "410").code(), errc::unavailable);
	EXPECT_EQ(get(at + "429").code(), errc::rate_limited);
	EXPECT_EQ(get(at + "500").code(), errc::http_status);
	EXPECT_EQ(get(at + "304").code(), errc::http_status);
	EXPECT_EQ(download(at + "404").code(), errc::http_status);
	EXPECT_EQ(got.body, "") << "an error's body is not a photo";
}

TEST_F(fetcher_test, posts_and_follows_no_redirect_then)
{
	const std::string at = "https://good.example/";
	fetcher f(http, limits);
	url u;

	ASSERT_TRUE(url::parse(at, &u));
	http.redirect(at, "/other");
	EXPECT_EQ(f.post_page(u, headers, "body", check, &got).code(),
		  errc::http_status);
	EXPECT_EQ(got.answer.status, 302);
	EXPECT_EQ(got.body, "");
	ASSERT_EQ(http.requests.size(), 1u);
	EXPECT_EQ(http.requests[0].method, http_method::post);
	EXPECT_EQ(http.requests[0].body, "body");
}

TEST_F(fetcher_test, tells_what_a_failed_page_says)
{
	http.on("https://good.example/", { 403, "the reason", {}, {} });
	EXPECT_EQ(get("https://good.example/").code(), errc::http_status);
	EXPECT_EQ(got.answer.status, 403);
	EXPECT_EQ(got.body, "the reason");
}

TEST_F(fetcher_test, tells_how_long_to_wait)
{
	const std::int64_t now = std::time(nullptr);
	const struct {
		std::string	value;
		long		least, most;
	} kValues[] = {
		{ "120", 120, 120 }, { "0", 0, 0 }, { "", 0, 0 },
		{ "-5", 0, 0 }, { "soon", 0, 0 }, { "99999999999", 0, 0 },
		{ "604801", 0, 0 }, { "Tue, 09 Jun 2026 12:30:56 GMT", 0, 0 },
	};
	int n = 0;

	for (const auto &v : kValues) {
		const std::string at = "https://good.example/" +
			std::to_string(n++);

		http.on(at, { 429, "", {{"Retry-After", v.value}}, {} });

		const error e = get(at);

		EXPECT_EQ(e.code(), errc::rate_limited);
		EXPECT_GE(e.retry_after().count(), v.least) << v.value;
		EXPECT_LE(e.retry_after().count(), v.most) << v.value;
	}
	http.on("https://good.example/503",
		{ 503, "", {{"retry-after", "7"}}, {} });
	EXPECT_EQ(get("https://good.example/503").retry_after().count(), 7);
	EXPECT_EQ(time_until(now - 1).count(), 0);
	EXPECT_GT(time_until(now + 100).count(), 90);
	EXPECT_LE(time_until(now + 100).count(), 100);
	EXPECT_EQ(time_until(now + 30 * 24 * 3600).count(), 0);
}

TEST_F(fetcher_test, passes_on_what_failed)
{
	http.on("https://good.example/",
		{ 200, "half", {}, error(errc::timed_out, "slow") });
	EXPECT_EQ(get("https://good.example/").message(), "slow");
}

TEST_F(fetcher_test, sends_no_header_with_a_line_break)
{
	headers = {{"User-Agent", "x\r\nCookie: y"}};
	EXPECT_EQ(get("https://good.example/").code(),
		  errc::invalid_argument);
	EXPECT_TRUE(http.requests.empty());
}

TEST_F(fetcher_test, media_do_not_wait_for_each_other)
{
	const auto start = std::chrono::steady_clock::now();
	request_pacer pacer;
	http_response res;
	url u;

	struct : http_sink {
		error write(const char *, std::size_t) override
		{
			return error();
		}
	} sink;

	limits.request_interval = std::chrono::seconds(20);
	fetcher f(http, limits, &pacer);
	http.on("https://good.example/", { 200, "photo", {}, {} });
	ASSERT_TRUE(url::parse("https://good.example/", &u));
	for (int i = 0; i < 3; i++)
		EXPECT_FALSE(f.download(u, headers, check, sink, &res));
	EXPECT_LT(std::chrono::steady_clock::now() - start,
		  std::chrono::seconds(10));
}

TEST_F(fetcher_test, media_may_take_long_but_not_stand_still)
{
	http.on("https://good.example/", { 200, "photo", {}, {} });
	EXPECT_FALSE(download("https://good.example/"));
	EXPECT_EQ(got.body, "photo");
	EXPECT_EQ(http.requests[0].total_timeout.count(), 0);
	EXPECT_EQ(http.requests[0].stall_timeout, limits.stall_timeout);
}

TEST(error, names_and_describes_every_code)
{
	for (int i = 0; i <= static_cast<int>(errc::internal); i++) {
		const errc c = static_cast<errc>(i);

		EXPECT_STRNE(errc_name(c), "unknown") << i;
		EXPECT_STRNE(errc_description(c), "unknown error") << i;
	}
	EXPECT_FALSE(error());
	EXPECT_TRUE(error(errc::timed_out, "x"));
}
