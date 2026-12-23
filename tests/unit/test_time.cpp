// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/time.hpp>

#include <gtest/gtest.h>

using libsocial::format_time;
using libsocial::parse_http_date;

TEST(time, reads_http_dates)
{
	std::int64_t t = 0;

	EXPECT_TRUE(parse_http_date("Tue, 09 Jun 2026 12:30:56 GMT", &t));
	EXPECT_EQ(t, 1781008256);
	EXPECT_TRUE(parse_http_date("Thu, 01 Jan 1970 00:00:00 GMT", &t));
	EXPECT_EQ(t, 0);
	EXPECT_TRUE(parse_http_date("Thu, 29 Feb 2024 23:59:59 GMT", &t));
	EXPECT_EQ(t, 1709251199);
}

TEST(time, refuses_other_dates)
{
	const char *const kBad[] = {
		"", "0", "Tue, 09 Jun 2026 12:30:56 UTC",
		"Tue, 9 Jun 2026 12:30:56 GMT", "Tue, 09 unJ 2026 12:30:56 GMT",
		"Tue, 31 Jun 2026 12:30:56 GMT",
		"Tue, 09 Jun 2026 24:30:56 GMT",
		"Tue, 09 Jun 2026 12:3x:56 GMT",
		"Tuesday, 09-Jun-26 12:30:56 GMT", "Tue Jun  9 12:30:56 2026",
	};
	std::int64_t t;

	for (const char *bad : kBad)
		EXPECT_FALSE(parse_http_date(bad, &t)) << bad;
}

TEST(time, formats_in_utc)
{
	EXPECT_EQ(format_time(0), "1970-01-01T00:00:00Z");
	EXPECT_EQ(format_time(1781008256), "2026-06-09T12:30:56Z");
	EXPECT_EQ(format_time(-1), "1969-12-31T23:59:59Z");
	EXPECT_EQ(format_time(INT64_MAX), "");
	EXPECT_EQ(format_time(253402300800), "");
}
