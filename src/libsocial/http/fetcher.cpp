// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/http/fetcher.hpp>
#include <libsocial/util/time.hpp>

#include <ctime>
#include <thread>

namespace libsocial {

static const int kMaxRedirects = 8;

http_sink::~http_sink(void) = default;
http_client::~http_client(void) = default;

static bool same_name(std::string_view a, std::string_view b)
{
	auto lower = [](char c) {
		return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c + 0;
	};

	if (a.size() != b.size())
		return false;
	for (std::size_t i = 0; i < a.size(); i++) {
		if (lower(a[i]) != lower(b[i]))
			return false;
	}
	return true;
}

const std::string *http_response::header(std::string_view name) const
{
	for (const http_header &h : headers) {
		if (same_name(h.name, name))
			return &h.value;
	}
	return nullptr;
}

/* Without the query: it is long, and may hold a signature. */
static std::string shown(const url &u)
{
	return u.scheme() + "://" + u.host() + u.path();
}

namespace {

class string_sink : public http_sink {
public:
	explicit string_sink(std::string *out) : out_(out) {}

	error write(const char *data, std::size_t size) override
	{
		out_->append(data, size);
		return error();
	}

private:
	std::string	*out_;
};

/*
 * Passes on the body of a success, and those of errors when asked to, but
 * never that of a redirect.
 */
class limited_sink : public http_sink {
public:
	limited_sink(http_sink &to, const http_response &res,
		     std::uint64_t max, bool errors_too, std::string what):
		to_(to), res_(res), max_(max), errors_too_(errors_too),
		what_(std::move(what))
	{
	}

	error write(const char *data, std::size_t size) override;

private:
	error too_large(void) const
	{
		return error(errc::too_large, what_ + " has more than " +
			     std::to_string(max_) + " bytes");
	}

	http_sink		&to_;
	const http_response	&res_;
	const std::uint64_t	max_;
	const bool		errors_too_;
	std::uint64_t		size_ = 0;
	const std::string	what_;
};

} /* namespace */

/* Whether the server announces more than "max" bytes. */
static bool announces_more(const http_response &res, std::uint64_t max)
{
	const std::string *length = res.header("Content-Length");
	std::uint64_t n = 0;

	if (!length || length->empty())
		return false;
	for (char c : *length) {
		if (c < '0' || c > '9')
			return false;
		n = n * 10 + static_cast<std::uint64_t>(c - '0');
		if (n > max)
			return true;
	}
	return false;
}

error limited_sink::write(const char *data, std::size_t size)
{
	if (size_ == 0 && announces_more(res_, max_))
		return too_large();
	if (size > max_ - size_)
		return too_large();
	size_ += size;
	if (res_.status < 200 || (res_.status > 299 && !errors_too_) ||
	    (res_.status > 299 && res_.status < 400))
		return error();
	return to_.write(data, size);
}

/* A line break in a header would begin another one. */
static error check_headers(const std::vector<http_header> &headers)
{
	for (const http_header &h : headers) {
		for (char c : h.name + h.value) {
			if (c == '\r' || c == '\n' || c == '\0')
				return error(errc::invalid_argument,
					     "a request header holds a line "
					     "break or a null byte");
		}
	}
	return error();
}

void request_pacer::wait(std::chrono::milliseconds interval)
{
	if (used_)
		std::this_thread::sleep_until(last_ + interval);
	last_ = std::chrono::steady_clock::now();
	used_ = true;
}

/* The body of an error is worth reading in a page, and is no photo. */
error fetcher::follow(url u, http_request req, const url_check &check,
		      std::uint64_t max_size, bool is_page, http_sink &body,
		      http_response *res, url *last)
{
	if (error e = check_headers(req.headers))
		return e;

	for (int hop = 0; hop <= kMaxRedirects; hop++) {
		if (u.scheme() != "https")
			return error(errc::refused_host, shown(u) +
				     " is not an https address");
		if (error e = check(u))
			return e;

		*res = http_response();
		req.url = u.str();

		limited_sink sink(body, *res, max_size, is_page,
				  shown(u));

		if (pacer_ && is_page)
			pacer_->wait(limits_.request_interval);
		if (error e = http_.send(req, sink, res))
			return e;

		const std::string *location = res->header("Location");

		if (res->status < 300 || res->status > 399 || !location ||
		    req.method != http_method::get) {
			*last = std::move(u);
			return error();
		}

		url next;

		if (!u.resolve(*location, &next))
			return error(errc::layout_changed, shown(u) +
				     " redirects to an address that is no "
				     "valid URL");
		u = std::move(next);
	}
	return error(errc::network_failed, shown(u) +
		     " is one redirect too many");
}

static const std::int64_t kLongestWait = 7 * 24 * 3600;

std::chrono::seconds time_until(std::int64_t unix_time)
{
	const std::int64_t now = std::time(nullptr);

	if (unix_time <= now || unix_time - now > kLongestWait)
		return std::chrono::seconds(0);
	return std::chrono::seconds(unix_time - now);
}

/* "Retry-After" is a number of seconds or a date. */
static std::chrono::seconds retry_after(const http_response &res)
{
	const std::string *v = res.header("Retry-After");
	std::int64_t t = 0;

	if (!v)
		return std::chrono::seconds(0);
	if (parse_http_date(*v, &t))
		return time_until(t);
	if (v->empty() || v->size() > 9 ||
	    v->find_first_not_of("0123456789") != std::string::npos)
		return std::chrono::seconds(0);
	t = std::stol(*v);
	return std::chrono::seconds(t > kLongestWait ? 0 : t);
}

static error check_status(const http_response &res, const url &u)
{
	if (res.status >= 200 && res.status <= 299)
		return error();

	const std::string what = shown(u) + " answered with status " +
		std::to_string(res.status);

	return error(res.status == 429 ? errc::rate_limited :
		     errc::http_status, what, retry_after(res));
}

error fetcher::request_page(const url &u, http_request req,
			    const url_check &check, page *out)
{
	http_response res;

	req.connect_timeout = limits_.connect_timeout;
	req.total_timeout = limits_.page_timeout;
	out->body.clear();

	string_sink sink(&out->body);

	if (error e = follow(u, std::move(req), check, limits_.max_page_size,
			     true, sink, &res, &out->address))
		return e;
	out->answer = res;
	if (res.status == 404 || res.status == 410)
		return error(errc::unavailable, shown(out->address) +
			     " does not exist");
	return check_status(res, out->address);
}

error fetcher::get_page(const url &u, const std::vector<http_header> &headers,
			const url_check &check, page *out)
{
	http_request req;

	req.headers = headers;
	return request_page(u, std::move(req), check, out);
}

error fetcher::post_page(const url &u, const std::vector<http_header> &headers,
			 const std::string &body, const url_check &check,
			 page *out)
{
	http_request req;

	req.method = http_method::post;
	req.headers = headers;
	req.body = body;
	return request_page(u, std::move(req), check, out);
}

error fetcher::download(const url &u, const std::vector<http_header> &headers,
			const url_check &check, http_sink &body,
			http_response *res)
{
	http_request req;
	url last;

	req.headers = headers;
	req.connect_timeout = limits_.connect_timeout;
	req.stall_timeout = limits_.stall_timeout;
	if (error e = follow(u, std::move(req), check, limits_.max_media_size,
			     false, body, res, &last))
		return e;
	return check_status(*res, last);
}

} /* namespace libsocial */
