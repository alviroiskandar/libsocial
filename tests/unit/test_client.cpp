// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The client with a platform made up for the test.
 */
#include <libsocial/platform/platform.hpp>

#include "../support/fake_http.hpp"

#include <gtest/gtest.h>

using namespace libsocial;

namespace {

class example_module : public platform_module {
public:
	platform_id id(void) const override
	{
		return static_cast<platform_id>(1000);
	}

	const char *name(void) const override { return "example"; }

	bool takes(const url &link) const override
	{
		return link.host_within("example.com") &&
		       link.segments().size() == 1;
	}

	error fetch(const call_context &ctx, const url &link,
		    post *out) const override
	{
		page p;
		error e = ctx.http.get_page(link, ctx.headers, [](const url &) {
			return error();
		}, &p);

		if (e)
			return e;
		out->id = link.segments()[0];
		out->text = p.body;
		return error();
	}

	error check_media(const url &) const override { return error(); }
};

class client_test : public testing::Test {
protected:
	error fetch(const std::string &link)
	{
		return fetch_post({ &module }, http, options, link, &got);
	}

	example_module	module;
	fake_http	http;
	client_options	options;
	post		got;
};

} /* namespace */

TEST_F(client_test, fetches_through_the_module)
{
	http.on("https://example.com/1", { 200, "text", {}, {} });
	EXPECT_FALSE(fetch("http://Example.com/1#top"));
	EXPECT_EQ(got.text, "text");
	EXPECT_EQ(got.id, "1");
	EXPECT_EQ(got.source_url, "http://Example.com/1#top");
	EXPECT_EQ(static_cast<int>(got.platform), 1000);
	EXPECT_TRUE(got.complete);
}

TEST_F(client_test, looks_like_a_browser_unless_told_otherwise)
{
	http.on("https://example.com/1", { 200, "text", {}, {} });
	EXPECT_FALSE(fetch("https://example.com/1"));
	EXPECT_EQ(http.requests[0].headers.size(), 11u);

	options.user_agent = "me/1.0";
	EXPECT_FALSE(fetch("https://example.com/1"));
	ASSERT_EQ(http.requests[1].headers.size(), 1u);
	EXPECT_EQ(http.requests[1].headers[0].name, "User-Agent");
	EXPECT_EQ(http.requests[1].headers[0].value, "me/1.0");
}

/* A browser never says one thing in one header and another in the next. */
TEST(browser_headers, name_one_version)
{
	std::string brands, agent;

	for (const http_header &h : browser_headers()) {
		if (h.name == "sec-ch-ua")
			brands = h.value;
		else if (h.name == "User-Agent")
			agent = h.value;
	}

	const std::size_t at = agent.find("Chrome/");

	ASSERT_NE(at, std::string::npos);
	EXPECT_EQ(brands, chrome_brands(std::atoi(&agent[at + 7])));

	/* As two versions of Chrome have sent it. */
	EXPECT_EQ(chrome_brands(155), "\"Google Chrome\";v=\"155\", "
		  "\"Chromium\";v=\"155\", \"Not(A:Brand\";v=\"24\"");
	EXPECT_EQ(chrome_brands(124), "\"Chromium\";v=\"124\", "
		  "\"Google Chrome\";v=\"124\", \"Not-A.Brand\";v=\"99\"");
}

TEST_F(client_test, applies_its_limits)
{
	options.max_page_size = 3;
	http.on("https://example.com/1", { 200, "text", {}, {} });
	EXPECT_EQ(fetch("https://example.com/1").code(), errc::too_large);
}

TEST_F(client_test, keeps_requests_apart_when_told)
{
	using clock = std::chrono::steady_clock;
	const std::string link = "https://example.com/1";
	platform_states states;
	auto run = [&]() {
		const clock::time_point start = clock::now();

		EXPECT_FALSE(fetch_post({ &module }, http, options, link, &got,
					&states));
		return clock::now() - start;
	};

	http.redirect(link, "/2");
	http.on("https://example.com/2", { 200, "text", {}, {} });
	run();
	options.request_interval = std::chrono::milliseconds(60);
	/* Two requests each: after the last one, and between the two. */
	EXPECT_GE(run(), std::chrono::milliseconds(110));
	EXPECT_GE(run(), std::chrono::milliseconds(110));
	EXPECT_EQ(http.requests.size(), 6u);
}

TEST_F(client_test, refuses_links_without_a_request)
{
	EXPECT_EQ(fetch("no link").code(), errc::invalid_url);
	EXPECT_EQ(fetch("ftp://example.com/1").code(), errc::invalid_url);
	EXPECT_EQ(fetch("http://example.com:81/1").code(), errc::invalid_url);
	EXPECT_EQ(fetch("https://example.org/1").code(),
		  errc::unsupported_url);
	EXPECT_EQ(fetch("https://example.com/").code(),
		  errc::unsupported_url);
	EXPECT_TRUE(http.requests.empty());
}

TEST_F(client_test, leaves_the_post_alone_on_failure)
{
	got.text = "before";
	http.on("https://example.com/1", { 500, "", {}, {} });
	EXPECT_EQ(fetch("https://example.com/1").code(), errc::http_status);
	EXPECT_EQ(got.text, "before");
}

TEST(client, the_public_class_answers_for_itself)
{
	client c, moved(std::move(c));
	post p;

	EXPECT_EQ(moved.fetch("https://example.org/", &p).code(),
		  errc::unsupported_url);
	EXPECT_EQ(moved.fetch("https://example.org/", nullptr).code(),
		  errc::invalid_argument);
	EXPECT_EQ(platform_of("https://example.org/"), platform_id::unknown);
	EXPECT_EQ(platform_of("nonsense"), platform_id::unknown);
	EXPECT_STREQ(platform_name(platform_id::unknown), "unknown");
}
