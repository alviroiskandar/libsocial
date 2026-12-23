// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/url.hpp>

namespace libsocial {

static bool is_digit(char c)
{
	return c >= '0' && c <= '9';
}

static bool is_alnum(char c)
{
	return is_digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static char to_lower(char c)
{
	return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

static std::string lower(std::string_view s)
{
	std::string out(s);

	for (char &c : out)
		c = to_lower(c);
	return out;
}

static void append_encoded(std::string *out, char c)
{
	static const char kHex[] = "0123456789ABCDEF";
	const unsigned char u = static_cast<unsigned char>(c);

	*out += '%';
	*out += kHex[u >> 4];
	*out += kHex[u & 15];
}

static int hex_value(char c)
{
	c = to_lower(c);
	if (is_digit(c))
		return c - '0';
	return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* A "%" that starts no escape stays as it is, as in browsers. */
static std::string decode(std::string_view s, bool plus_is_space)
{
	std::string out;

	for (std::size_t i = 0; i < s.size(); i++) {
		if (s[i] == '%' && i + 2 < s.size() &&
		    hex_value(s[i + 1]) >= 0 && hex_value(s[i + 2]) >= 0) {
			out += static_cast<char>(hex_value(s[i + 1]) * 16 +
						 hex_value(s[i + 2]));
			i += 2;
		} else {
			out += s[i] == '+' && plus_is_space ? ' ' : s[i];
		}
	}
	return out;
}

static bool valid_host(std::string_view host)
{
	std::size_t label = 0;

	if (host.empty() || host.size() > 253)
		return false;
	for (char c : host) {
		if (c == '.') {
			if (label == 0)
				return false;
			label = 0;
		} else if (is_alnum(c) || c == '-') {
			label++;
		} else {
			return false;
		}
	}
	return label != 0;
}

static bool parse_port(std::string_view s, int *out)
{
	int port = 0;

	if (s.empty() || s.size() > 5)
		return false;
	for (char c : s) {
		if (!is_digit(c))
			return false;
		port = port * 10 + (c - '0');
	}
	*out = port;
	return port >= 1 && port <= 65535;
}

/* RFC 3986, 5.2.4: takes "." and ".." out of a path. */
static std::string remove_dot_segments(std::string_view path)
{
	std::string out;

	while (!path.empty()) {
		const std::size_t end = path.find('/', 1);
		const std::string_view part = path.substr(0, end);

		path.remove_prefix(part.size());
		if (part == "/..") {
			const std::size_t cut = out.rfind('/');

			out.erase(cut == std::string::npos ? 0 : cut);
		}
		if (part != "/." && part != "/..")
			out += part;
		else if (path.empty())
			out += '/';
	}
	return out.empty() ? "/" : out;
}

bool url::parse(std::string_view text, url *out)
{
	std::string clean;
	url u;

	for (char c : text) {
		if (static_cast<unsigned char>(c) <= ' ' || c == 0x7f ||
		    c == '\\')
			return false;
		/* Browsers encode these as well; a host refuses them. */
		if (static_cast<unsigned char>(c) >= 0x80)
			append_encoded(&clean, c);
		else
			clean += c;
	}

	std::string_view rest = clean;

	rest = rest.substr(0, rest.find('#'));

	const std::size_t colon = rest.find("://");

	if (colon == std::string_view::npos)
		return false;
	u.scheme_ = lower(rest.substr(0, colon));
	if (u.scheme_ != "http" && u.scheme_ != "https")
		return false;
	rest.remove_prefix(colon + 3);

	const std::size_t end = rest.find_first_of("/?");
	std::string_view authority = rest.substr(0, end);

	rest.remove_prefix(authority.size());

	const std::size_t port = authority.find(':');

	if (port != std::string_view::npos) {
		if (!parse_port(authority.substr(port + 1), &u.port_))
			return false;
		if (u.port_ == (u.scheme_ == "https" ? 443 : 80))
			u.port_ = 0;
		authority = authority.substr(0, port);
	}
	if (!valid_host(authority))
		return false;
	u.host_ = lower(authority);

	const std::size_t mark = rest.find('?');

	if (mark != std::string_view::npos)
		u.query_ = std::string(rest.substr(mark + 1));
	u.path_ = remove_dot_segments(rest.substr(0, mark));

	*out = std::move(u);
	return true;
}

bool url::resolve(std::string_view reference, url *out) const
{
	const std::string origin = scheme_ + "://" + host_ +
		(port_ ? ":" + std::to_string(port_) : "");
	const std::size_t end = reference.find_first_of("/?#");
	const std::size_t colon = reference.find(':');

	if (colon != std::string_view::npos && colon < end)
		return parse(reference, out);
	if (reference.substr(0, 2) == "//")
		return parse(scheme_ + ":" + std::string(reference), out);
	if (reference.empty() || reference[0] == '#') {
		*out = *this;
		return true;
	}
	if (reference[0] == '/')
		return parse(origin + std::string(reference), out);
	if (reference[0] == '?')
		return parse(origin + path_ + std::string(reference), out);
	return parse(origin + path_.substr(0, path_.rfind('/') + 1) +
		     std::string(reference), out);
}

bool url::host_within(std::string_view domain) const
{
	if (host_ == domain)
		return true;
	return host_.size() > domain.size() &&
	       host_[host_.size() - domain.size() - 1] == '.' &&
	       host_.compare(host_.size() - domain.size(), domain.size(),
			     domain) == 0;
}

std::vector<std::string> url::segments(void) const
{
	std::vector<std::string> out;
	std::string_view rest = path_;

	while (!rest.empty()) {
		const std::size_t end = rest.find('/');

		if (end != 0)
			out.push_back(decode(rest.substr(0, end), false));
		if (end == std::string_view::npos)
			break;
		rest.remove_prefix(end + 1);
	}
	return out;
}

bool url::parameter(std::string_view name, std::string *out) const
{
	std::string_view rest = query_;

	while (!rest.empty()) {
		const std::size_t end = rest.find('&');
		const std::string_view part = rest.substr(0, end);
		const std::size_t eq = part.find('=');

		if (decode(part.substr(0, eq), true) == name) {
			*out = eq == std::string_view::npos ? "" :
				decode(part.substr(eq + 1), true);
			return true;
		}
		if (end == std::string_view::npos)
			break;
		rest.remove_prefix(end + 1);
	}
	return false;
}

void url::remove_parameter(std::string_view name)
{
	std::string_view rest = query_;
	std::string kept;

	while (!rest.empty()) {
		const std::size_t end = rest.find('&');
		const std::string_view part = rest.substr(0, end);

		if (decode(part.substr(0, part.find('=')), true) != name) {
			if (!kept.empty())
				kept += '&';
			kept += part;
		}
		if (end == std::string_view::npos)
			break;
		rest.remove_prefix(end + 1);
	}
	query_ = std::move(kept);
}

bool url::upgrade(void)
{
	if (scheme_ == "http") {
		if (port_ != 0)
			return false;
		scheme_ = "https";
	}
	return true;
}

std::string url::str(void) const
{
	std::string out = scheme_ + "://" + host_;

	if (port_ != 0)
		out += ":" + std::to_string(port_);
	out += path_;
	if (!query_.empty())
		out += "?" + query_;
	return out;
}

std::string url_encode(std::string_view text)
{
	std::string out;

	for (char c : text) {
		if (is_alnum(c) || c == '-' || c == '.' || c == '_' ||
		    c == '~')
			out += c;
		else
			append_encoded(&out, c);
	}
	return out;
}

} /* namespace libsocial */
