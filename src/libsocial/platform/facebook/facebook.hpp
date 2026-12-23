// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Facebook: docs/platforms/facebook.md has what this rests on.
 */
#ifndef LIBSOCIAL__PLATFORM__FACEBOOK__FACEBOOK__HPP
#define LIBSOCIAL__PLATFORM__FACEBOOK__FACEBOOK__HPP

#include <libsocial/platform/platform.hpp>

namespace libsocial {

class facebook_module : public platform_module {
public:
	platform_id id(void) const override { return platform_id::facebook; }
	const char *name(void) const override { return "facebook"; }

	bool takes(const url &link) const override;
	error fetch(const fetch_context &ctx, const url &link,
		    post *out) const override;
	error check_media(const url &u) const override;
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__FACEBOOK__FACEBOOK__HPP */
