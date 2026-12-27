// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The HTTP client made with Asio, for the table of backends. It is built
 * only with the option LIBSOCIAL_ASIO.
 */
#ifndef LIBSOCIAL__HTTP__ASIO_CLIENT__HPP
#define LIBSOCIAL__HTTP__ASIO_CLIENT__HPP

#include <libsocial/http.hpp>

namespace libsocial {

/* nullptr when the system has no descriptors left for it. */
std::unique_ptr<http_client> make_asio_http_client(void);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__HTTP__ASIO_CLIENT__HPP */
