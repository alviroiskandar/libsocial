// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/html.hpp>

#include <cstdint>

namespace libsocial {

static char to_lower(char c)
{
	return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

static bool is_letter(char c)
{
	c = to_lower(c);
	return c >= 'a' && c <= 'z';
}

static bool is_space(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

static std::string lower(std::string_view s)
{
	std::string out(s);

	for (char &c : out)
		c = to_lower(c);
	return out;
}

void html_scanner::skip_spaces(void)
{
	while (at_ < page_.size() && is_space(page_[at_]))
		at_++;
}

bool html_scanner::next(void)
{
	for (;;) {
		at_ = page_.find('<', at_);
		if (at_ == std::string_view::npos || at_ + 1 >= page_.size()) {
			at_ = page_.size();
			return false;
		}
		if (page_.compare(at_, 4, "<!--") == 0) {
			const std::size_t end = page_.find("-->", at_ + 4);

			at_ = end == std::string_view::npos ? page_.size() :
				end + 3;
			continue;
		}
		at_++;
		if (is_letter(page_[at_]))
			break;
	}

	const std::size_t start = at_;

	while (at_ < page_.size() && !is_space(page_[at_]) &&
	       page_[at_] != '>' && page_[at_] != '/')
		at_++;
	name_ = lower(page_.substr(start, at_ - start));
	read_attributes();
	read_raw_text();
	return true;
}

void html_scanner::read_attributes(void)
{
	attributes_.clear();
	for (;;) {
		while (at_ < page_.size() &&
		       (is_space(page_[at_]) || page_[at_] == '/'))
			at_++;
		if (at_ >= page_.size())
			return;
		if (page_[at_] == '>') {
			at_++;
			return;
		}

		std::size_t start = at_++;

		while (at_ < page_.size() && !is_space(page_[at_]) &&
		       page_[at_] != '=' && page_[at_] != '>' &&
		       page_[at_] != '/')
			at_++;

		std::string name = lower(page_.substr(start, at_ - start));
		std::string_view value;

		skip_spaces();
		if (at_ < page_.size() && page_[at_] == '=') {
			at_++;
			skip_spaces();
			if (at_ >= page_.size())
				return;
			if (page_[at_] == '"' || page_[at_] == '\'') {
				const char quote = page_[at_++];
				const std::size_t end = page_.find(quote, at_);

				value = page_.substr(at_, end - at_);
				at_ = end == std::string_view::npos ?
					page_.size() : end + 1;
			} else {
				start = at_;
				while (at_ < page_.size() &&
				       !is_space(page_[at_]) &&
				       page_[at_] != '>')
					at_++;
				value = page_.substr(start, at_ - start);
			}
		}
		attributes_.emplace_back(std::move(name), value);
	}
}

/*
 * The text of these elements is not markup: a "<a" in a script is no
 * link. It ends at the element's own end tag and nowhere else.
 */
void html_scanner::read_raw_text(void)
{
	raw_text_ = std::string_view();
	if (name_ != "script" && name_ != "style" && name_ != "textarea" &&
	    name_ != "title")
		return;

	const std::size_t start = at_;

	for (;;) {
		at_ = page_.find("</", at_);
		if (at_ == std::string_view::npos) {
			at_ = page_.size();
			break;
		}

		const std::size_t after = at_ + 2 + name_.size();

		if (lower(page_.substr(at_ + 2, name_.size())) == name_ &&
		    (after >= page_.size() || is_space(page_[after]) ||
		     page_[after] == '>' || page_[after] == '/'))
			break;
		at_ += 2;
	}
	raw_text_ = page_.substr(start, at_ - start);
}

std::string_view html_scanner::text(void) const
{
	const std::string_view rest = page_.substr(at_);

	return rest.substr(0, rest.find('<'));
}

bool html_scanner::attribute(std::string_view name, std::string *out) const
{
	for (const auto &a : attributes_) {
		if (a.first == name) {
			*out = html_decode(a.second);
			return true;
		}
	}
	return false;
}

static void append_utf8(std::string *out, std::uint32_t c)
{
	if (c == 0 || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
		c = 0xfffd;
	if (c < 0x80) {
		*out += static_cast<char>(c);
	} else if (c < 0x800) {
		*out += static_cast<char>(0xc0 | (c >> 6));
		*out += static_cast<char>(0x80 | (c & 0x3f));
	} else if (c < 0x10000) {
		*out += static_cast<char>(0xe0 | (c >> 12));
		*out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
		*out += static_cast<char>(0x80 | (c & 0x3f));
	} else {
		*out += static_cast<char>(0xf0 | (c >> 18));
		*out += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
		*out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
		*out += static_cast<char>(0x80 | (c & 0x3f));
	}
}

/* "#123" or "#x7b". */
static bool parse_numeric(std::string_view ref, std::uint32_t *out)
{
	std::uint32_t base = 10, value = 0;

	ref.remove_prefix(1);
	if (!ref.empty() && to_lower(ref[0]) == 'x') {
		base = 16;
		ref.remove_prefix(1);
	}
	if (ref.empty())
		return false;
	for (char c : ref) {
		std::uint32_t digit;

		c = to_lower(c);
		if (c >= '0' && c <= '9')
			digit = static_cast<std::uint32_t>(c - '0');
		else if (base == 16 && c >= 'a' && c <= 'f')
			digit = static_cast<std::uint32_t>(c - 'a' + 10);
		else
			return false;
		/* Large enough to be invalid, small enough not to wrap. */
		if (value <= 0x10ffff)
			value = value * base + digit;
	}
	*out = value;
	return true;
}

std::string html_decode(std::string_view text)
{
	static const struct {
		std::string_view	name;
		std::uint32_t		value;
	} kNamed[] = {
		{ "amp", '&' }, { "lt", '<' }, { "gt", '>' },
		{ "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xa0 },
	};
	static const std::size_t kLongest = 10;
	std::string out;

	while (!text.empty()) {
		const std::size_t start = text.find('&');

		out += text.substr(0, start);
		if (start == std::string_view::npos)
			break;
		text.remove_prefix(start);

		const std::size_t end = text.substr(0, kLongest + 2).find(';');
		const std::string_view ref = end == std::string_view::npos ?
			std::string_view() : text.substr(1, end - 1);
		std::uint32_t value = 0;
		bool known = !ref.empty() && ref[0] == '#' &&
			     parse_numeric(ref, &value);

		for (const auto &n : kNamed) {
			if (ref == n.name) {
				value = n.value;
				known = true;
			}
		}
		if (known) {
			append_utf8(&out, value);
			text.remove_prefix(end + 1);
		} else {
			out += '&';
			text.remove_prefix(1);
		}
	}
	return out;
}

} /* namespace libsocial */
