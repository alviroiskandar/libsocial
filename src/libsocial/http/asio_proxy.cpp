// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/http/asio_answer.hpp>
#include <libsocial/http/asio_proxy.hpp>

#include <arpa/inet.h>
#include <netinet/in.h>

#include <cstdint>
#include <cstdlib>

namespace libsocial {

/* curl's, when the variable names none. */
static const int kDefaultPort = 1080;

/* An empty variable is as good as none. */
static const char *variable(const char *name)
{
	const char *value = std::getenv(name);

	return value && *value ? value : nullptr;
}

static int hex_value(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

static std::string decode(std::string_view s)
{
	std::string out;

	for (std::size_t i = 0; i < s.size(); i++) {
		if (s[i] == '%' && i + 2 < s.size() &&
		    hex_value(s[i + 1]) >= 0 && hex_value(s[i + 2]) >= 0) {
			out += static_cast<char>(hex_value(s[i + 1]) * 16 +
						 hex_value(s[i + 2]));
			i += 2;
		} else {
			out += s[i];
		}
	}
	return out;
}

static std::string base64(std::string_view s)
{
	static const char kDigits[] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
		"0123456789+/";
	std::string out;

	for (std::size_t i = 0; i < s.size(); i += 3) {
		const std::string_view part = s.substr(i, 3);
		std::uint32_t bits = 0;

		for (std::size_t k = 0; k < 3; k++)
			bits = bits << 8 | (k < part.size() ?
				static_cast<unsigned char>(part[k]) : 0u);
		for (std::size_t k = 0; k < 4; k++)
			out += k > part.size() ? '=' :
				kDigits[bits >> (18 - 6 * k) & 63];
	}
	return out;
}

/* Digits only, and not more than "max". */
static bool parse_int(std::string_view s, int max, int *out)
{
	int n = 0;

	if (s.empty())
		return false;
	for (char c : s) {
		if (c < '0' || c > '9')
			return false;
		n = n * 10 + (c - '0');
		if (n > max)
			return false;
	}
	*out = n;
	return true;
}

/* An IPv6 address, or what may be a name; some have an underscore. */
static bool valid_host(const std::string &host, bool in_brackets)
{
	in6_addr ignored;

	if (in_brackets)
		return inet_pton(AF_INET6, host.c_str(), &ignored) == 1;
	if (host.empty())
		return false;
	for (char c : host) {
		if ((c < 'a' || c > 'z') && (c < 'A' || c > 'Z') &&
		    (c < '0' || c > '9') && c != '-' && c != '.' && c != '_')
			return false;
	}
	return true;
}

/* None of the messages has the text in it: it may hold a password. */
error parse_proxy(std::string_view text, http_proxy *out)
{
	const error unreadable(errc::network_failed,
			       "the proxy named in the environment cannot be "
			       "read");
	const std::size_t mark = text.find("://");
	http_proxy p;

	if (mark != std::string_view::npos) {
		const std::string_view kind = text.substr(0, mark);

		if (!same_text(kind, "http"))
			return is_header_name(kind) ?
				error(errc::network_failed,
				      "the proxy named in the environment is "
				      "of the kind " + std::string(kind) +
				      ", but only http is supported") :
				unreadable;
		text.remove_prefix(mark + 3);
	}
	text = text.substr(0, text.find_first_of("/?#"));

	const std::size_t at = text.find('@');

	if (at != std::string_view::npos) {
		const std::string_view user = text.substr(0, at);
		const std::size_t colon = user.find(':');
		const std::string password =
			colon == std::string_view::npos ? "" :
			decode(user.substr(colon + 1));

		p.authorization = "Basic " +
			base64(decode(user.substr(0, colon)) + ":" + password);
		text.remove_prefix(at + 1);
	}

	const bool in_brackets = !text.empty() && text[0] == '[';
	const std::size_t end = in_brackets ? text.find(']') : text.find(':');
	const std::size_t skip = in_brackets ? 1 : 0;

	if (in_brackets && end == std::string_view::npos)
		return unreadable;
	p.host = std::string(text.substr(skip, end - skip));
	if (!valid_host(p.host, in_brackets))
		return unreadable;

	text.remove_prefix(end == std::string_view::npos ? text.size() :
			   end + skip);
	p.port = kDefaultPort;
	if (!text.empty() &&
	    (text[0] != ':' || !parse_int(text.substr(1), 65535, &p.port) ||
	     p.port == 0))
		return unreadable;
	*out = std::move(p);
	return error();
}

/* "192.0.2.1", or "192.0.2.0/24" for all that start with those bits. */
static bool matches_address(const std::string &pattern, in_addr host)
{
	const std::size_t slash = pattern.find('/');
	in_addr net;
	int bits = 32;

	if (slash != std::string::npos &&
	    !parse_int(std::string_view(pattern).substr(slash + 1), 32, &bits))
		return false;
	if (inet_pton(AF_INET, pattern.substr(0, slash).c_str(), &net) != 1)
		return false;
	/* No bits mean all of them to curl, not that every address is it. */
	if (bits == 0)
		bits = 32;
	return (ntohl(net.s_addr ^ host.s_addr) >> (32 - bits)) == 0;
}

/* A domain with all that is below it, with or without a leading dot. */
static bool matches_name(std::string_view pattern, std::string_view host)
{
	if (!pattern.empty() && pattern.back() == '.')
		pattern.remove_suffix(1);
	if (!pattern.empty() && pattern.front() == '.')
		pattern.remove_prefix(1);
	if (pattern.empty() || pattern.size() > host.size())
		return false;
	if (pattern.size() < host.size() &&
	    host[host.size() - pattern.size() - 1] != '.')
		return false;
	return same_text(pattern, host.substr(host.size() - pattern.size()));
}

bool is_excepted(std::string_view no_proxy, const std::string &host)
{
	static const char kBetween[] = ", \t";
	in_addr address;
	const bool is_address = inet_pton(AF_INET, host.c_str(),
					  &address) == 1;

	if (no_proxy == "*")
		return true;
	while (!no_proxy.empty()) {
		const std::size_t end = no_proxy.find_first_of(kBetween);
		const std::string pattern(no_proxy.substr(0, end));

		if (!pattern.empty() &&
		    (is_address ? matches_address(pattern, address) :
		     matches_name(pattern, host)))
			return true;
		if (end == std::string_view::npos)
			break;
		no_proxy.remove_prefix(end + 1);
	}
	return false;
}

error proxy_from_environment(const url &u, http_proxy *out)
{
	const char *except = variable("no_proxy");
	const char *proxy = nullptr;

	*out = http_proxy();
	if (!except)
		except = variable("NO_PROXY");
	if (except && is_excepted(except, u.host()))
		return error();

	/*
	 * Not HTTP_PROXY: in a CGI program, that is the header "Proxy" of
	 * whoever sent the request.
	 */
	if (u.scheme() == "http") {
		proxy = variable("http_proxy");
	} else {
		proxy = variable("https_proxy");
		if (!proxy)
			proxy = variable("HTTPS_PROXY");
	}
	if (!proxy)
		proxy = variable("all_proxy");
	if (!proxy)
		proxy = variable("ALL_PROXY");
	return proxy ? parse_proxy(proxy, out) : error();
}

} /* namespace libsocial */
