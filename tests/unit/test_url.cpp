// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/url.hpp>

#include <gtest/gtest.h>

using libsocial::url;

static std::string normal(const std::string &text)
{
	url u;

	return url::parse(text, &u) ? u.str() : "refused";
}

static std::string resolved(const std::string &base, const std::string &ref)
{
	url b, u;

	EXPECT_TRUE(url::parse(base, &b));
	return b.resolve(ref, &u) ? u.str() : "refused";
}

TEST(url, takes_a_url_apart)
{
	url u;

	ASSERT_TRUE(url::parse("HTTPS://WWW.Example.com:8443/a/b%20c/?x=1&y"
			       "=2#frag", &u));
	EXPECT_EQ(u.scheme(), "https");
	EXPECT_EQ(u.host(), "www.example.com");
	EXPECT_EQ(u.port(), 8443);
	EXPECT_EQ(u.path(), "/a/b%20c/");
	EXPECT_EQ(u.query(), "x=1&y=2");
	EXPECT_EQ(u.segments(), (std::vector<std::string>{"a", "b c"}));
	EXPECT_EQ(u.str(), "https://www.example.com:8443/a/b%20c/?x=1&y=2");
}

TEST(url, writes_equal_urls_alike)
{
	EXPECT_EQ(normal("https://example.com"), "https://example.com/");
	EXPECT_EQ(normal("https://example.com:443/"), "https://example.com/");
	EXPECT_EQ(normal("http://example.com:80?q"), "http://example.com/?q");
	EXPECT_EQ(normal("https://e.com/a/./b/../c"), "https://e.com/a/c");
	EXPECT_EQ(normal("https://e.com/../../a/.."), "https://e.com/");
	EXPECT_EQ(normal("https://e.com/caf\xc3\xa9"),
		  "https://e.com/caf%C3%A9");
}

TEST(url, refuses_what_parsers_read_differently)
{
	const char *const kBad[] = {
		"", "example.com", "/path", "ftp://example.com/",
		"file:///etc/passwd", "javascript://example.com/", "https://",
		"https:///path", "https://user@example.com/",
		"https://facebook.com@evil.example/",
		"https://user:pw@example.com/", "https://example.com\\@evil/",
		"https://exa mple.com/", "https://example.com/a b",
		"https://example.com/\n", "https://example.com/\x7f",
		"https://.example.com/", "https://example..com/",
		"https://example.com./", "https://[::1]/",
		"https://ex\xc3\xa4mple.com/", "https://ex_ample.com/",
		"https://example.com:/", "https://example.com:0/",
		"https://example.com:65536/", "https://example.com:4x/",
		"https://example.com:1:2/",
	};

	for (const char *bad : kBad)
		EXPECT_EQ(normal(bad), "refused") << bad;
	EXPECT_EQ(normal(std::string("https://a.com/\0b", 16)), "refused");
	EXPECT_EQ(normal("https://" + std::string(254, 'a') + "/"), "refused");
}

TEST(url, compares_hosts_by_label)
{
	url u;

	ASSERT_TRUE(url::parse("https://www.example.com/", &u));
	EXPECT_TRUE(u.host_within("example.com"));
	EXPECT_TRUE(u.host_within("www.example.com"));
	EXPECT_FALSE(u.host_within("ample.com"));
	EXPECT_FALSE(u.host_within("m.example.com"));
	ASSERT_TRUE(url::parse("https://example.com.evil.net/", &u));
	EXPECT_FALSE(u.host_within("example.com"));
}

TEST(url, finds_and_removes_parameters)
{
	std::string v;
	url u;

	ASSERT_TRUE(url::parse("https://e.com/?a=1&b=x%26y+z&c&a=2&%64=5%",
			       &u));
	EXPECT_TRUE(u.parameter("a", &v));
	EXPECT_EQ(v, "1");
	EXPECT_TRUE(u.parameter("b", &v));
	EXPECT_EQ(v, "x&y z");
	EXPECT_TRUE(u.parameter("c", &v));
	EXPECT_EQ(v, "");
	EXPECT_TRUE(u.parameter("d", &v));
	EXPECT_EQ(v, "5%");
	EXPECT_FALSE(u.parameter("e", &v));
	u.remove_parameter("a");
	EXPECT_EQ(u.query(), "b=x%26y+z&c&%64=5%");
	u.remove_parameter("e");
	EXPECT_EQ(u.query(), "b=x%26y+z&c&%64=5%");
}

TEST(url, resolves_references)
{
	const std::string base = "https://e.com/a/b?q=1";

	EXPECT_EQ(resolved(base, "https://o.org/x"), "https://o.org/x");
	EXPECT_EQ(resolved(base, "//o.org/x"), "https://o.org/x");
	EXPECT_EQ(resolved(base, "/x?y=https://z/"),
		  "https://e.com/x?y=https://z/");
	EXPECT_EQ(resolved(base, "x"), "https://e.com/a/x");
	EXPECT_EQ(resolved(base, "../x"), "https://e.com/x");
	EXPECT_EQ(resolved(base, "?r=2"), "https://e.com/a/b?r=2");
	EXPECT_EQ(resolved(base, "#f"), base);
	EXPECT_EQ(resolved(base, ""), base);
	EXPECT_EQ(resolved(base, "mailto:a@b.c"), "refused");
	EXPECT_EQ(resolved(base, "//a@b.c/"), "refused");
	EXPECT_EQ(resolved("http://127.0.0.1:81/a", "b"),
		  "http://127.0.0.1:81/b");
}

TEST(url, upgrades_to_https)
{
	url u;

	ASSERT_TRUE(url::parse("http://e.com/a", &u));
	EXPECT_TRUE(u.upgrade());
	EXPECT_EQ(u.str(), "https://e.com/a");
	ASSERT_TRUE(url::parse("http://e.com:8080/a", &u));
	EXPECT_FALSE(u.upgrade());
}

TEST(url, encodes)
{
	EXPECT_EQ(libsocial::url_encode("https://e.com/?a=b c~"),
		  "https%3A%2F%2Fe.com%2F%3Fa%3Db%20c~");
}
