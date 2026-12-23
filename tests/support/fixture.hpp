// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#ifndef LIBSOCIAL__TESTS__FIXTURE__HPP
#define LIBSOCIAL__TESTS__FIXTURE__HPP

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

/* A file below tests/fixtures/. */
inline std::string fixture(const std::string &name)
{
	std::ifstream in(LIBSOCIAL_FIXTURES "/" + name, std::ios::binary);

	if (!in)
		throw std::runtime_error("no fixture " + name);
	return std::string(std::istreambuf_iterator<char>(in), {});
}

#endif /* #ifndef LIBSOCIAL__TESTS__FIXTURE__HPP */
