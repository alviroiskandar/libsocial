// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/version.h>

#include <gtest/gtest.h>

#include <string>

TEST(version, the_library_and_its_header_agree)
{
	EXPECT_STREQ(libsocial_version(), LIBSOCIAL_VERSION_STRING);
}

TEST(version, the_string_is_made_of_the_numbers)
{
	EXPECT_EQ(std::to_string(LIBSOCIAL_VERSION_MAJOR) + "." +
		  std::to_string(LIBSOCIAL_VERSION_MINOR) + "." +
		  std::to_string(LIBSOCIAL_VERSION_PATCH),
		  LIBSOCIAL_VERSION_STRING);
}
