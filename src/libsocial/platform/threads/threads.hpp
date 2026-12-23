// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Threads: docs/platforms/threads.md has what this rests on.
 */
#ifndef LIBSOCIAL__PLATFORM__THREADS__THREADS__HPP
#define LIBSOCIAL__PLATFORM__THREADS__THREADS__HPP

#include <libsocial/platform/platform.hpp>

namespace libsocial {

class threads_module : public platform_module {
public:
	platform_id id(void) const override { return platform_id::threads; }
	const char *name(void) const override { return "threads"; }

	bool takes(const url &link) const override;
	error fetch(const fetch_context &ctx, const url &link,
		    post *out) const override;
	error check_media(const url &u) const override;
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__THREADS__THREADS__HPP */
