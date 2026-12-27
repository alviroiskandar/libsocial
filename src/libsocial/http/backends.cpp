// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The HTTP clients that this build of the library has.
 */
#include <libsocial/http.hpp>

#ifdef LIBSOCIAL_ASIO
#include <libsocial/http/asio_client.hpp>
#endif
#ifdef LIBSOCIAL_CRNET
#include <libsocial/http/crnet_client.hpp>
#endif

namespace libsocial {

using maker = std::unique_ptr<http_client> (*)(void);

/* A client that is optional has its row between #ifdef and #endif. */
static const struct {
	http_backend	backend;
	maker		make;
} kBackends[] = {
	{ http_backend::curl, make_curl_http_client },
#ifdef LIBSOCIAL_ASIO
	{ http_backend::asio, make_asio_http_client },
#endif
#ifdef LIBSOCIAL_CRNET
	{ http_backend::crnet, make_crnet_http_client },
#endif
};

static maker maker_of(http_backend b)
{
	for (const auto &row : kBackends) {
		if (row.backend == b)
			return row.make;
	}
	return nullptr;
}

bool has_http_backend(http_backend b) noexcept
{
	return maker_of(b) != nullptr;
}

std::unique_ptr<http_client> make_http_client(http_backend b)
{
	const maker make = maker_of(b);

	return make ? make() : nullptr;
}

} /* namespace libsocial */
