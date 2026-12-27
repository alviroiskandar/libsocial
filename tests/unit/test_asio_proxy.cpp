// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/http/asio_proxy.hpp>

#include <gtest/gtest.h>

#include <cstdlib>

using namespace libsocial;

namespace {

class proxy_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		for (const char *name : { "http_proxy", "HTTP_PROXY",
					  "https_proxy", "HTTPS_PROXY",
					  "all_proxy", "ALL_PROXY",
					  "no_proxy", "NO_PROXY" })
			unsetenv(name);
	}

	/* "host:port", "" for none and "error" for one that is refused. */
	static std::string chosen(const char *address)
	{
		http_proxy p;
		url u;

		EXPECT_TRUE(url::parse(address, &u));
		if (proxy_from_environment(u, &p))
			return "error";
		return p.host.empty() ? "" :
			p.host + ":" + std::to_string(p.port);
	}

	static void set(const char *name, const char *value)
	{
		setenv(name, value, 1);
	}
};

} /* namespace */

TEST(parse_proxy, takes_what_curl_takes)
{
	static const struct {
		const char	*text;
		const char	*host;
		int		port;
		const char	*authorization;
	} kCases[] = {
		{ "proxy.example", "proxy.example", 1080, "" },
		{ "proxy.example:3128", "proxy.example", 3128, "" },
		{ "http://proxy.example:3128/", "proxy.example", 3128, "" },
		{ "HTTP://proxy_1:1/path?query", "proxy_1", 1, "" },
		{ "192.0.2.1:8080", "192.0.2.1", 8080, "" },
		{ "http://[2001:db8::1]:8080", "2001:db8::1", 8080, "" },
		{ "[::1]", "::1", 1080, "" },
		{ "http://user:pass@h:1", "h", 1, "Basic dXNlcjpwYXNz" },
		{ "http://user@h:1", "h", 1, "Basic dXNlcjo=" },
		{ "u%40a:p%3a%2F@h:1", "h", 1, "Basic dUBhOnA6Lw==" },
		{ "u:a%zz@h:1", "h", 1, "Basic dTphJXp6" },
		{ ":@h:1", "h", 1, "Basic Og==" },
	};

	for (const auto &c : kCases) {
		http_proxy p;
		const error e = parse_proxy(c.text, &p);

		EXPECT_FALSE(e) << c.text << ": " << e.message();
		EXPECT_EQ(p.host, c.host) << c.text;
		EXPECT_EQ(p.port, c.port) << c.text;
		EXPECT_EQ(p.authorization, c.authorization) << c.text;
	}
}

TEST(parse_proxy, refuses_the_rest_without_showing_it)
{
	for (const char *text : { "", "http://", "h:", "h:0", "h:65536",
				  "h:1x", "h:-1", "a b", "http://a:b@secret@h",
				  "[::1", "[::1]x", "[::1]:", "[h]:1", "::1",
				  "u:secret@:1", "h\r\nX: secret",
				  "s ecret://h" }) {
		http_proxy p;
		const error e = parse_proxy(text, &p);

		EXPECT_EQ(e.code(), errc::network_failed) << text;
		EXPECT_EQ(e.message().find("ecret"), std::string::npos)
			<< e.message();
		EXPECT_EQ(p.host, "") << text;
	}
}

TEST(parse_proxy, names_a_kind_that_it_does_not_know)
{
	for (const char *kind : { "https", "socks4", "socks4a", "socks5",
				  "socks5h", "ftp" }) {
		http_proxy p;
		const error e = parse_proxy(std::string(kind) +
					    "://u:secret@h:1", &p);

		EXPECT_EQ(e.code(), errc::network_failed) << kind;
		EXPECT_NE(e.message().find(kind), std::string::npos)
			<< e.message();
		EXPECT_EQ(e.message().find("secret"), std::string::npos)
			<< e.message();
	}
}

TEST(is_excepted, matches_as_curl_does)
{
	static const struct {
		const char	*list;
		const char	*host;
		bool		excepted;
	} kCases[] = {
		{ "*", "a.example", true },
		{ "", "a.example", false },
		{ "a.example", "a.example", true },
		{ "A.Example", "a.example", true },
		{ ".a.example", "a.example", true },
		{ "a.example.", "a.example", true },
		{ "a.example", "b.a.example", true },
		{ ".a.example", "b.a.example", true },
		{ "a.example", "ba.example", false },
		{ "b.a.example", "a.example", false },
		{ "x, y a.example", "a.example", true },
		{ "x,,a.example", "a.example", true },
		{ "*,x", "a.example", false },
		{ ".", "a.example", false },
		{ "192.0.2.1", "192.0.2.1", true },
		{ "192.0.2.2", "192.0.2.1", false },
		{ "2.1", "192.0.2.1", false },
		{ "192.0.2.0/24", "192.0.2.1", true },
		{ "192.0.3.0/24", "192.0.2.1", false },
		{ "192.0.2.0/33", "192.0.2.1", false },
		{ "192.0.2.0/", "192.0.2.1", false },
		{ "0.0.0.0/0", "192.0.2.1", false },
		{ "128.0.0.0/1", "192.0.2.1", true },
		{ "192.0.2.1/32", "192.0.2.1", true },
	};

	for (const auto &c : kCases)
		EXPECT_EQ(is_excepted(c.list, c.host), c.excepted)
			<< c.list << " " << c.host;
}

TEST_F(proxy_test, reads_the_variables_of_curl)
{
	EXPECT_EQ(chosen("http://a.example/"), "");

	/* Whoever sends a request to a CGI program sets this one. */
	set("HTTP_PROXY", "evil:1");
	EXPECT_EQ(chosen("http://a.example/"), "");
	EXPECT_EQ(chosen("https://a.example/"), "");

	set("ALL_PROXY", "upper:1");
	EXPECT_EQ(chosen("http://a.example/"), "upper:1");
	set("all_proxy", "lower:1");
	EXPECT_EQ(chosen("https://a.example/"), "lower:1");

	set("http_proxy", "plain:1");
	EXPECT_EQ(chosen("http://a.example/"), "plain:1");
	EXPECT_EQ(chosen("https://a.example/"), "lower:1");

	set("HTTPS_PROXY", "secure:1");
	EXPECT_EQ(chosen("https://a.example/"), "secure:1");
	set("https_proxy", "");
	EXPECT_EQ(chosen("https://a.example/"), "secure:1");
	set("https_proxy", "first:1");
	EXPECT_EQ(chosen("https://a.example/"), "first:1");

	set("NO_PROXY", "a.example");
	EXPECT_EQ(chosen("https://a.example/"), "");
	EXPECT_EQ(chosen("https://b.example/"), "first:1");
	set("no_proxy", "b.example");
	EXPECT_EQ(chosen("https://a.example/"), "first:1");

	/* It is not gone around. */
	set("https_proxy", "socks5://first:1");
	EXPECT_EQ(chosen("https://a.example/"), "error");
	EXPECT_EQ(chosen("https://b.example/"), "");
}
