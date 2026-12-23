// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/time.hpp>

#include <cstdio>
#include <ctime>

namespace libsocial {

static bool parse_number(std::string_view s, int *out)
{
	*out = 0;
	for (char c : s) {
		if (c < '0' || c > '9')
			return false;
		*out = *out * 10 + (c - '0');
	}
	return !s.empty();
}

/* Not strptime(): its names of months depend on the locale. */
bool parse_http_date(std::string_view text, std::int64_t *out)
{
	static const std::string_view kForm = "Aaa, 00 Aaa 0000 00:00:00 GMT";
	static const std::string_view kMonths =
		"JanFebMarAprMayJunJulAugSepOctNovDec";
	struct tm tm = {};

	if (text.size() != kForm.size())
		return false;
	for (std::size_t i = 0; i < kForm.size(); i++) {
		if (kForm[i] != '0' && kForm[i] != 'A' && kForm[i] != 'a' &&
		    text[i] != kForm[i])
			return false;
	}

	const std::size_t month = kMonths.find(text.substr(8, 3));

	if (month == std::string_view::npos || month % 3 != 0 ||
	    !parse_number(text.substr(5, 2), &tm.tm_mday) ||
	    !parse_number(text.substr(12, 4), &tm.tm_year) ||
	    !parse_number(text.substr(17, 2), &tm.tm_hour) ||
	    !parse_number(text.substr(20, 2), &tm.tm_min) ||
	    !parse_number(text.substr(23, 2), &tm.tm_sec))
		return false;
	tm.tm_mon = static_cast<int>(month / 3);
	tm.tm_year -= 1900;

	const int day = tm.tm_mday;

	if (tm.tm_hour > 23 || tm.tm_min > 59 || tm.tm_sec > 60)
		return false;
	*out = timegm(&tm);
	/* timegm() turns the 31st of June into the 1st of July. */
	return tm.tm_mday == day || tm.tm_sec == 60;
}

std::string format_time(std::int64_t unix_time)
{
	const time_t t = static_cast<time_t>(unix_time);
	char buf[64];
	struct tm tm;

	if (!gmtime_r(&t, &tm) || tm.tm_year < -900 || tm.tm_year > 8099)
		return "";
	std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
		      tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
		      tm.tm_hour, tm.tm_min, tm.tm_sec);
	return buf;
}

} /* namespace libsocial */
