// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/json_writer.hpp>

#include <cstdio>

namespace libsocial {

/* The length of the character that begins there, 0 if it is not one. */
static std::size_t utf8_length(std::string_view s)
{
	const auto at = [&](std::size_t i) {
		return static_cast<unsigned char>(s[i]);
	};
	const unsigned c = at(0);
	const std::size_t n = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 :
		c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;

	if (n == 0 || n > s.size())
		return 0;
	for (std::size_t i = 1; i < n; i++) {
		if ((at(i) & 0xc0) != 0x80)
			return 0;
	}
	/* Forms longer than needed, surrogates, and beyond U+10FFFF. */
	if ((c == 0xe0 && at(1) < 0xa0) || (c == 0xed && at(1) > 0x9f) ||
	    (c == 0xf0 && at(1) < 0x90) || (c == 0xf4 && at(1) > 0x8f))
		return 0;
	return n;
}

std::string json_quote(std::string_view text)
{
	std::string out = "\"";

	while (!text.empty()) {
		const std::size_t n = utf8_length(text);
		const char c = text[0];

		if (n == 0) {
			out += "\xef\xbf\xbd";
		} else if (c == '"' || c == '\\') {
			out += '\\';
			out += c;
		} else if (c == '\n') {
			out += "\\n";
		} else if (n == 1 && static_cast<unsigned char>(c) < 0x20) {
			char buf[8];

			std::snprintf(buf, sizeof(buf), "\\u%04x",
				      static_cast<unsigned>(c));
			out += buf;
		} else {
			out += text.substr(0, n);
		}
		text.remove_prefix(n ? n : 1);
	}
	return out + '"';
}

} /* namespace libsocial */
