// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/capi.hpp>

#include "../support/fake_http.hpp"
#include "../support/fixture.hpp"

#include <gtest/gtest.h>

#include <filesystem>

extern "C" int check_capi(struct libsocial_client *client,
			  const char *directory);

TEST(capi, works_from_c)
{
	const std::string cdn = "https://scontent.example.cdninstagram.com/";
	const std::string photo = "_n.heic?stp=dst-jpg_e35_tt6&oh=signature"
				  "&oe=00000000";
	auto http = std::make_shared<fake_http>();
	std::string dir = (std::filesystem::temp_directory_path() /
			   "libsocial-capi-XXXXXX").string();
	libsocial_client *client = nullptr;

	http->on("https://www.instagram.com/p/ExampleCod1/",
		 { 200, fixture("instagram/several.html"), {}, {} });
	for (const char *id : { "11", "13" })
		http->on(cdn + "v/t51.82787-15/" + id + photo,
			 { 200, "\xff\xd8\xff\xe0 photo", {}, {} });
	http->on(cdn + "o1/v/12.mp4?_nc_vs=x&oh=signature",
		 { 200, std::string("\0\0\0\x18" "ftypisom....", 16), {}, {} });

	ASSERT_NE(mkdtemp(dir.data()), nullptr);
	ASSERT_EQ(libsocial_client_new(&client), LIBSOCIAL_OK);
	client->options.http = http;
	EXPECT_EQ(check_capi(client, dir.c_str()), 0);
	libsocial_client_free(client);
	std::filesystem::remove_all(dir);
}

namespace {

struct throwing_http : libsocial::http_client {
	libsocial::error send(const libsocial::http_request &,
			      libsocial::http_sink &,
			      libsocial::http_response *) override
	{
		if (memory)
			throw std::bad_alloc();
		throw 42;
	}

	bool	memory = true;
};

} /* namespace */

TEST(capi, tells_how_long_to_wait)
{
	auto http = std::make_shared<fake_http>();
	libsocial_client client;
	libsocial_post *post = nullptr;

	client.options.http = http;
	http->on("https://www.instagram.com/p/a/",
		 { 429, "", {{"Retry-After", "60"}}, {} });
	EXPECT_EQ(libsocial_client_retry_after(&client), 0);
	EXPECT_EQ(libsocial_fetch(&client, "https://www.instagram.com/p/a/",
				  &post), LIBSOCIAL_ERR_RATE_LIMITED);
	EXPECT_EQ(libsocial_client_retry_after(&client), 60);
}

TEST(capi, lets_no_exception_out)
{
	auto http = std::make_shared<throwing_http>();
	libsocial_client client;
	libsocial_post *post = nullptr;

	client.options.http = http;
	EXPECT_EQ(libsocial_fetch(&client, "https://fb.com/1", &post),
		  LIBSOCIAL_ERR_OUT_OF_MEMORY);
	EXPECT_STREQ(libsocial_client_error(&client), "out of memory");
	http->memory = false;
	EXPECT_EQ(libsocial_fetch(&client, "https://fb.com/1", &post),
		  LIBSOCIAL_ERR_INTERNAL);
	EXPECT_EQ(post, nullptr);
}

TEST(capi, gives_the_shared_post)
{
	const char *link = "https://www.facebook.com/example.owner/posts/"
			   "2000000000000001";
	auto http = std::make_shared<fake_http>();
	const libsocial_post *shared;
	libsocial_post *post = nullptr;
	libsocial_client client;

	client.options.http = http;
	http->on(link, { 200, fixture("facebook/shared_photo.html"), {}, {} });
	ASSERT_EQ(libsocial_fetch(&client, link, &post), LIBSOCIAL_OK);
	shared = libsocial_post_shared(post);
	ASSERT_NE(shared, nullptr);
	EXPECT_STREQ(libsocial_post_text(shared), "The other's text");
	EXPECT_EQ(libsocial_post_platform(shared),
		  LIBSOCIAL_PLATFORM_FACEBOOK);
	EXPECT_EQ(libsocial_post_media_count(shared), 1u);
	EXPECT_EQ(libsocial_post_shared(shared), nullptr);
	libsocial_post_free(post);
}

TEST(capi, gives_the_links)
{
	libsocial_post post;

	post.p.links = {{ "https://example.com/", "A page" }};
	EXPECT_EQ(libsocial_post_link_count(&post), 1u);
	EXPECT_STREQ(libsocial_post_link_url(&post, 0), "https://example.com/");
	EXPECT_STREQ(libsocial_post_link_title(&post, 0), "A page");
	EXPECT_STREQ(libsocial_post_link_url(&post, 1), "");
}
