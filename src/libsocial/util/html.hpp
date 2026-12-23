// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Reads the start tags of an HTML page in their order, with their
 * attributes. It builds no tree and never fails: a page is what a
 * platform sent, and what is not understood is passed over.
 */
#ifndef LIBSOCIAL__UTIL__HTML__HPP
#define LIBSOCIAL__UTIL__HTML__HPP

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace libsocial {

class html_scanner {
public:
	/* The page has to outlive the scanner. */
	explicit html_scanner(std::string_view page) : page_(page) {}

	/* Goes to the next start tag. False at the end of the page. */
	bool next(void);

	/* In lower case. */
	const std::string &name(void) const { return name_; }

	/* False when the tag lacks it. References are decoded. */
	bool attribute(std::string_view name, std::string *out) const;

	/*
	 * What is between the tags of script, style, textarea and title,
	 * as it is in the page; empty for all other elements.
	 */
	std::string_view raw_text(void) const { return raw_text_; }

	/* What follows the tag up to the next one, as it is in the page. */
	std::string_view text(void) const;

private:
	void read_attributes(void);
	void read_raw_text(void);
	void skip_spaces(void);

	std::string_view	page_;
	std::size_t		at_ = 0;
	std::string		name_;
	std::string_view	raw_text_;

	/* Names in lower case, values as they are in the page. */
	std::vector<std::pair<std::string, std::string_view>> attributes_;
};

/*
 * Replaces character references: the numeric ones, and of the named ones
 * those that escaping makes. Others stay as they are.
 */
std::string html_decode(std::string_view text);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__UTIL__HTML__HPP */
