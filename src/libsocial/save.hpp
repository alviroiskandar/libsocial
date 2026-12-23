// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Writing a post to a directory (docs/design.md section 6, Saving).
 */
#ifndef LIBSOCIAL__SAVE__HPP
#define LIBSOCIAL__SAVE__HPP

#include <libsocial/http/fetcher.hpp>
#include <libsocial/libsocial.hpp>
#include <libsocial/platform/platform.hpp>

namespace libsocial {

error save_post(const platform_module &m, fetcher &http,
		const std::vector<http_header> &headers, const post &p,
		const std::string &directory, const save_options &options,
		saved_files *out);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__SAVE__HPP */
