// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The HTTP client the library sends its requests with. A program can
 * bring its own by implementing http_client and passing it in
 * client_options (docs/design.md section 4, HTTP).
 */
#ifndef LIBSOCIAL__HTTP__HPP
#define LIBSOCIAL__HTTP__HPP

#include <libsocial/error.hpp>
#include <libsocial/export.h>

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace libsocial {

struct http_header {
	std::string	name;
	std::string	value;
};

enum class http_method {
	get,
	post,
};

struct http_request {
	http_method			method = http_method::get;
	std::string			url;
	std::vector<http_header>	headers;

	/* What a POST sends; empty for a GET. */
	std::string			body;

	/* Zero means no limit. */
	std::chrono::milliseconds	connect_timeout{0};
	std::chrono::milliseconds	total_timeout{0};

	/* The longest time in which no byte arrives; zero for no limit. */
	std::chrono::milliseconds	stall_timeout{0};
};

struct http_response {
	int				status = 0;
	std::vector<http_header>	headers;

	/* The first header of that name, in any case, or nullptr. */
	LIBSOCIAL_API const std::string *header(std::string_view name) const;
};

/* Takes a body, piece by piece. */
class LIBSOCIAL_API http_sink {
public:
	virtual ~http_sink(void);
	virtual error write(const char *data, std::size_t size) = 0;
};

class LIBSOCIAL_API http_client {
public:
	virtual ~http_client(void);

	/*
	 * Makes one request. The status and the headers are in the
	 * response before the first byte goes to the sink. When the sink
	 * returns an error, the transfer ends with it.
	 *
	 * It is no error of the client's when the status is one: it
	 * returns every answer it gets. It follows no redirects, sends no
	 * cookies or other headers that identify the user, does not try
	 * again, and reports a body that is cut off as an error. The body
	 * arrives without its Content-Encoding.
	 */
	virtual error send(const http_request &req, http_sink &body,
			   http_response *res) = 0;
};

/*
 * The client that is used when a program brings none, made with libcurl.
 * It takes a proxy from the environment, as curl does. nullptr when
 * libcurl cannot be set up.
 */
LIBSOCIAL_API std::unique_ptr<http_client> make_curl_http_client(void);

/*
 * The clients that the library knows. It always has the one made with
 * libcurl; the others only if it was built with them (docs/development.md,
 * Building). The C API has the same numbers, which never change.
 */
enum class http_backend {
	curl = 1,
	asio = 2,
	crnet = 3,
};

/* Whether this library was built with it. */
LIBSOCIAL_API bool has_http_backend(http_backend b) noexcept;

/*
 * One of them, for client_options::http. nullptr when the library was built
 * without it, or it cannot be set up.
 */
LIBSOCIAL_API std::unique_ptr<http_client> make_http_client(http_backend b);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__HTTP__HPP */
