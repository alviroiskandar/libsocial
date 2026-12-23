// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The fixtures have the structure of X's answers, with made-up names, IDs
 * and texts.
 */
#include <libsocial/platform/platform.hpp>

#include "../support/fake_http.hpp"
#include "../support/fixture.hpp"

#include <gtest/gtest.h>

#include <ctime>

using namespace libsocial;

static const std::string kId = "1000000000000000001";
static const std::string kLink = "https://x.com/example_owner/status/" + kId;
static const std::string kGuest = "https://api.x.com/1.1/guest/activate.json";

namespace {

/* Any query for the post is the same to these tests. */
class x_http : public fake_http {
public:
	error send(const http_request &req, http_sink &body,
		   http_response *res) override
	{
		const std::string query = "https://api.x.com/graphql/";
		http_request r = req;

		if (r.url.compare(0, query.size(), query) == 0) {
			EXPECT_NE(r.url.find("%22restId%22%3A%22" + kId),
				  std::string::npos);
			r.url = "query";
		}
		return fake_http::send(r, body, res);
	}
};

class x_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		http.on(kGuest, { 200, "{\"guest_token\":\"t1\"}", {}, {} });
	}

	void on(const std::string &name)
	{
		http.on("query", { 200, fixture("x/" + name), {}, {} });
	}

	error fetch(const std::string &link = kLink)
	{
		post p;
		error e = fetch_post(all_platforms(), http, client_options(),
				     link, &p, &states);

		got = std::move(p);
		return e;
	}

	/* With a client of its own. */
	error fetch_fixture(const std::string &name)
	{
		http = x_http();
		states.clear();
		SetUp();
		on(name);
		return fetch();
	}

	static std::string sent(const http_request &r, const char *name)
	{
		for (const http_header &h : r.headers) {
			if (h.name == name)
				return h.value;
		}
		return "";
	}

	x_http		http;
	platform_states	states;
	post		got;
};

} /* namespace */

TEST_F(x_test, takes_every_form_of_link)
{
	const std::string kPaths[] = {
		"example_owner/status/" + kId, "wrong/status/" + kId + "/",
		"i/status/" + kId, "i/web/status/" + kId,
		"example_owner/statuses/" + kId,
		"example_owner/status/" + kId + "/photo/1",
		"example_owner/status/" + kId + "?s=20&t=x",
	};

	for (const char *host : { "https://x.com/", "https://twitter.com/",
				  "http://www.twitter.com/",
				  "https://mobile.twitter.com/",
				  "https://mobile.x.com/" }) {
		for (const std::string &path : kPaths)
			EXPECT_EQ(platform_of(host + path), platform_id::x)
				<< host << path;
	}
	for (const char *other : { "", "example_owner", "status/1",
				   "a/status/", "a/status/1x", "a/b/status/1",
				   "a/likes/1", "i/web/x/status/1",
				   "a/status/111111111111111111111" })
		EXPECT_EQ(platform_of(std::string("https://x.com/") + other),
			  platform_id::unknown) << other;
	EXPECT_EQ(platform_of("https://notx.com/a/status/1"),
		  platform_id::unknown);
	EXPECT_EQ(platform_of("https://api.x.com/a/status/1"),
		  platform_id::unknown);
}

TEST_F(x_test, reads_a_text)
{
	const error e = fetch_fixture("text.json");

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(got.platform, platform_id::x);
	EXPECT_EQ(got.id, kId);
	EXPECT_EQ(got.url, kLink);
	EXPECT_EQ(got.text, "It\xe2\x80\x99s Q&A <time> "
			    "https://example.com/?a=1&b=2");
	EXPECT_EQ(got.created_at, 1700000000);
	EXPECT_EQ(got.author.id, "77");
	EXPECT_EQ(got.author.username, "example_owner");
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_EQ(got.author.url, "https://x.com/example_owner");
	EXPECT_TRUE(got.media.empty());
	EXPECT_TRUE(got.complete) << got.missing;
}

TEST_F(x_test, reads_photos_in_full_size)
{
	EXPECT_FALSE(fetch_fixture("photos.json"));
	EXPECT_EQ(got.text, "Look \xf0\x9f\x98\xad\xf0\x9f\x98\xad")
		<< "counted in characters, without the link to the photos";
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 2u);
	EXPECT_EQ(got.media[0].url,
		  "https://pbs.twimg.com/media/Photo10.jpg?name=orig");
	EXPECT_EQ(got.media[0].width, 2560);
	EXPECT_EQ(got.media[0].description, "A cat");
	EXPECT_EQ(got.media[1].id, "11");
}

TEST_F(x_test, reads_the_best_video)
{
	EXPECT_FALSE(fetch_fixture("video.json"));
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 2u);
	EXPECT_EQ(got.media[0].type, media_type::video);
	EXPECT_EQ(got.media[0].url, "https://video.twimg.com/v/30/vid/avc1/"
				    "1088x1920/a.mp4?tag=29");
	EXPECT_EQ(got.media[0].width, 1088);
	EXPECT_EQ(got.media[0].height, 1920);
	EXPECT_EQ(got.media[1].url,
		  "https://video.twimg.com/tweet_video/G.mp4");
	EXPECT_EQ(got.media[1].width, 0);
}

TEST_F(x_test, survives_a_video_without_files)
{
	EXPECT_FALSE(fetch_fixture("video_empty.json"));
	EXPECT_TRUE(got.media.empty());
	EXPECT_FALSE(got.complete);
}

TEST_F(x_test, reads_long_texts_whole)
{
	EXPECT_FALSE(fetch_fixture("long.json"));
	EXPECT_EQ(got.text, "The beginning of a long text "
			    "https://example.com/long and > its &amp; end "
			    "\xe3\x83\x8b\xe3\x83\x88\xe3\x83\xaa");
	EXPECT_EQ(got.media.size(), 1u);
	EXPECT_TRUE(got.complete) << got.missing;

	EXPECT_FALSE(fetch_fixture("long_cut.json"));
	EXPECT_EQ(got.text, "The beginning");
	EXPECT_FALSE(got.complete);
}

TEST_F(x_test, keeps_a_quoted_post_apart)
{
	EXPECT_FALSE(fetch_fixture("quote.json"));
	EXPECT_EQ(got.text, "wait, what???");
	EXPECT_EQ(got.author.username, "example_owner");
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].id, "10");
	EXPECT_FALSE(got.complete);
	EXPECT_NE(got.missing.find("quotes"), std::string::npos);
}

TEST_F(x_test, tells_the_failures_apart)
{
	EXPECT_FALSE(fetch_fixture("wrapped.json"));
	EXPECT_EQ(got.text, "Wrapped");
	EXPECT_EQ(fetch_fixture("missing.json").code(), errc::unavailable);
	EXPECT_EQ(fetch_fixture("protected.json").code(), errc::unavailable);
	EXPECT_EQ(fetch_fixture("other.json").code(), errc::layout_changed);
}

TEST_F(x_test, uses_a_token_again)
{
	on("text.json");
	EXPECT_FALSE(fetch());
	EXPECT_FALSE(fetch());
	EXPECT_EQ(http.urls(), (std::vector<std::string>{ kGuest, "query",
							  "query" }));
	EXPECT_EQ(http.requests[0].method, http_method::post);
	EXPECT_EQ(sent(http.requests[0], "Authorization").substr(0, 7),
		  "Bearer ");
	EXPECT_EQ(sent(http.requests[1], "x-guest-token"), "t1");
	EXPECT_EQ(sent(http.requests[2], "x-guest-token"), "t1");
}

TEST_F(x_test, gets_a_new_token_once)
{
	const std::string expired =
		"{\"errors\":[{\"code\":239,\"message\":\"Bad guest token\"}]}";

	http.on(kGuest, { 200, "{\"guest_token\":\"t2\"}", {}, {} });
	http.on("query", { 403, expired, {}, {} });
	on("text.json");
	EXPECT_FALSE(fetch());
	EXPECT_EQ(http.urls(), (std::vector<std::string>{ kGuest, "query",
							  kGuest, "query" }));
	EXPECT_EQ(sent(http.requests[3], "x-guest-token"), "t2");

	http = x_http();
	states.clear();
	SetUp();
	http.on("query", { 403, expired, {}, {} });
	EXPECT_EQ(fetch().code(), errc::http_status);
	EXPECT_EQ(http.requests.size(), 4u);
}

TEST_F(x_test, says_when_the_limit_ends)
{
	const std::string reset = std::to_string(std::time(nullptr) + 300);

	http.on("query", { 429, "", {{"x-rate-limit-reset", reset}}, {} });

	const error e = fetch();

	EXPECT_EQ(e.code(), errc::rate_limited);
	EXPECT_GT(e.retry_after().count(), 290);
	EXPECT_LE(e.retry_after().count(), 300);
}

TEST_F(x_test, takes_a_refusal_as_one)
{
	http.on("query", { 403, "{\"errors\":[{\"code\":1}]}", {}, {} });
	EXPECT_EQ(fetch().code(), errc::http_status);
	EXPECT_EQ(http.requests.size(), 2u);

	http.on("query", { 429, "", {}, {} });
	http.on("query", { 422, "{\"errors\":[]}", {}, {} });
	fetch();
	EXPECT_EQ(fetch().code(), errc::rate_limited);
	EXPECT_EQ(fetch().code(), errc::layout_changed);
}
