// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#ifndef LIBSOCIAL__UTIL__TIME__HPP
#define LIBSOCIAL__UTIL__TIME__HPP

#include <cstdint>
#include <string>
#include <string_view>

namespace libsocial {

/*
 * A date as servers send it, "Tue, 09 Jun 2026 12:30:56 GMT", as Unix
 * time. The two older forms that RFC 9110 knows are not read.
 */
bool parse_http_date(std::string_view text, std::int64_t *out);

/* "2026-06-09T12:30:56Z", or nothing for a year that is not four digits. */
std::string format_time(std::int64_t unix_time);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__UTIL__TIME__HPP */
