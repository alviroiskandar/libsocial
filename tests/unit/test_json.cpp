// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/json.hpp>

#include <gtest/gtest.h>

using namespace libsocial;

TEST(json, refuses_what_is_not_json)
{
	const std::string kBad[] = {
		"", "{", "{\"a\":1,}", "{'a':1}", "[1] [2]", "\"\xff\"",
		std::string(100000, '['),
		std::string(600, '[') + std::string(600, ']'),
	};
	json_document doc;

	for (const std::string &bad : kBad)
		EXPECT_FALSE(doc.parse(bad)) << bad.substr(0, 20);
	EXPECT_TRUE(doc.parse(std::string(400, '[') + std::string(400, ']')));
}

TEST(json, finds_objects_in_the_order_of_the_text)
{
	json_document doc;
	json_object o;
	std::int64_t n = 0;
	auto has_id = [](const json_object &c) {
		return !json_string(c, "/id").empty();
	};

	ASSERT_TRUE(doc.parse("{\"x\":[0,{\"id\":\"a\",\"n\":1,"
			      "\"y\":{\"id\":\"b\"}},{\"id\":\"c\"}]}"));
	ASSERT_TRUE(doc.find(has_id, &o));
	EXPECT_EQ(json_string(o, "/id"), "a");
	EXPECT_TRUE(json_get(o, "/n", &n));
	EXPECT_EQ(n, 1);
	EXPECT_FALSE(doc.find([](const json_object &) { return false; }, &o));
}

TEST(json, gets_only_fields_of_the_right_type)
{
	json_document doc;
	json_object o, inner;
	json_array list;
	std::string s = "kept";
	std::int64_t n = 7;

	ASSERT_TRUE(doc.parse("{\"o\":{\"s\":\"x\\u00e9\",\"n\":null},"
			      "\"l\":[{\"s\":\"in\"}]}"));
	ASSERT_TRUE(doc.find([](const json_object &) { return true; }, &o));
	EXPECT_TRUE(json_get(o, "/o", &inner));
	EXPECT_EQ(json_string(inner, "/s"), "x\xc3\xa9");
	EXPECT_EQ(json_string(o, "/o/s"), "x\xc3\xa9");
	EXPECT_EQ(json_string(o, "/l/0/s"), "in");
	EXPECT_TRUE(json_get(o, "/l", &list));
	EXPECT_EQ(list.size(), 1u);
	EXPECT_FALSE(json_get(o, "/o/n", &s));
	EXPECT_FALSE(json_get(o, "/l/1/s", &s));
	EXPECT_FALSE(json_get(o, "/l", &s));
	EXPECT_FALSE(json_get(o, "/o/s", &n));
	EXPECT_EQ(s, "kept");
	EXPECT_EQ(n, 7);
}
