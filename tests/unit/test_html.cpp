// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/html.hpp>

#include <gtest/gtest.h>

using libsocial::html_decode;
using libsocial::html_scanner;

/* The names of all start tags, separated by spaces. */
static std::string names(std::string_view page)
{
	html_scanner scan(page);
	std::string out;

	while (scan.next())
		out += scan.name() + " ";
	return out;
}

TEST(html, reads_attributes)
{
	html_scanner scan("text <META Property=\"og:title\" content='a &amp; b'"
			  " x=1 y = \"2\" empty z/>rest");
	std::string v;

	ASSERT_TRUE(scan.next());
	EXPECT_EQ(scan.name(), "meta");
	EXPECT_TRUE(scan.attribute("property", &v));
	EXPECT_EQ(v, "og:title");
	EXPECT_TRUE(scan.attribute("content", &v));
	EXPECT_EQ(v, "a & b");
	EXPECT_TRUE(scan.attribute("x", &v));
	EXPECT_EQ(v, "1");
	EXPECT_TRUE(scan.attribute("y", &v));
	EXPECT_EQ(v, "2");
	EXPECT_TRUE(scan.attribute("empty", &v));
	EXPECT_EQ(v, "");
	EXPECT_TRUE(scan.attribute("z", &v));
	EXPECT_FALSE(scan.attribute("nothing", &v));
	EXPECT_FALSE(scan.next());
	EXPECT_FALSE(scan.next());
}

TEST(html, the_first_of_two_equal_attributes_counts)
{
	html_scanner scan("<a href=1 href=2>");
	std::string v;

	ASSERT_TRUE(scan.next());
	EXPECT_TRUE(scan.attribute("href", &v));
	EXPECT_EQ(v, "1");
}

TEST(html, passes_over_what_is_no_start_tag)
{
	EXPECT_EQ(names("<!DOCTYPE html><p>a < b</p><!-- <i> --><b>"), "p b ");
	EXPECT_EQ(names("<a title='>'><b>"), "a b ");
	EXPECT_EQ(names("<!-- never closed <a>"), "");
}

TEST(html, scripts_are_text)
{
	html_scanner scan("<script type=x>if (a<b) \"</scripts><a>\"</SCRIPT >"
			  "<p>");

	ASSERT_TRUE(scan.next());
	EXPECT_EQ(scan.raw_text(), "if (a<b) \"</scripts><a>\"");
	ASSERT_TRUE(scan.next());
	EXPECT_EQ(scan.name(), "p");
	EXPECT_EQ(scan.raw_text(), "");
	EXPECT_FALSE(scan.next());
}

TEST(html, survives_a_page_cut_off_anywhere)
{
	const std::string page = "<!-- c --><a href=\"x\" b='y' c = d><script>"
				 "1</script><title>&amp;</title>";

	for (std::size_t n = 0; n <= page.size(); n++) {
		/* A copy of its own, for the sanitizer to see its end. */
		const std::vector<char> cut(page.begin(), page.begin() +
					    static_cast<std::ptrdiff_t>(n));
		html_scanner scan(std::string_view(cut.data(), cut.size()));
		std::string v;

		while (scan.next()) {
			scan.attribute("href", &v);
			html_decode(scan.raw_text());
		}
	}
}

TEST(html, gives_the_text_after_a_tag)
{
	html_scanner scan("<a>one &amp; <b/>two</b><c>");

	ASSERT_TRUE(scan.next());
	EXPECT_EQ(scan.text(), "one &amp; ");
	ASSERT_TRUE(scan.next());
	EXPECT_EQ(scan.text(), "two");
	ASSERT_TRUE(scan.next());
	EXPECT_EQ(scan.text(), "");
}

TEST(html, decodes_references)
{
	EXPECT_EQ(html_decode("&lt;&gt;&amp;&quot;&apos;&#39;"), "<>&\"''");
	EXPECT_EQ(html_decode("&#x2022;&#8226;&#x1F600;"),
		  "\xe2\x80\xa2\xe2\x80\xa2\xf0\x9f\x98\x80");
	EXPECT_EQ(html_decode("&nbsp;&#233;"), "\xc2\xa0\xc3\xa9");
	EXPECT_EQ(html_decode("&amp;lt;"), "&lt;");
}

TEST(html, leaves_what_is_no_reference)
{
	EXPECT_EQ(html_decode("a & b &unknown; &; &# &#; &#x; &#12a; &amp"),
		  "a & b &unknown; &; &# &#; &#x; &#12a; &amp");
	EXPECT_EQ(html_decode("&#0;&#xD800;&#99999999;"),
		  "\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd");
}
