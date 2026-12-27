// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The HTTP client made with crnet, Chromium's network stack behind a C API
 * (docs/design.md section 4, The crnet backend). Only in builds with
 * LIBSOCIAL_CRNET.
 */
#ifndef LIBSOCIAL__HTTP__CRNET_CLIENT__HPP
#define LIBSOCIAL__HTTP__CRNET_CLIENT__HPP

#include <libsocial/http.hpp>

namespace libsocial {

/*
 * nullptr when libcrnet.so is not found or lacks something, when it cannot
 * start its threads, or when this process was forked from one that had
 * started them.
 */
std::unique_ptr<http_client> make_crnet_http_client(void);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__HTTP__CRNET_CLIENT__HPP */
