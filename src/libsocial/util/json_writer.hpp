// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#ifndef LIBSOCIAL__UTIL__JSON_WRITER__HPP
#define LIBSOCIAL__UTIL__JSON_WRITER__HPP

#include <string>
#include <string_view>

namespace libsocial {

/*
 * A JSON string with its quotes. Bytes that are not UTF-8 become U+FFFD,
 * so that the result is valid whatever a page held.
 */
std::string json_quote(std::string_view text);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__UTIL__JSON_WRITER__HPP */
