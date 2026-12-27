// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Runs another program to its end (docs/design.md section 10, Running a
 * program).
 */
#ifndef LIBSOCIAL__UTIL__PROCESS__HPP
#define LIBSOCIAL__UTIL__PROCESS__HPP

#include <libsocial/error.hpp>

#include <chrono>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace libsocial {

struct process_request {
	/* With a slash it is a path; otherwise it is looked for in PATH. */
	std::string			program;

	/* Without the program's name, which goes before them. */
	std::vector<std::string>	arguments;

	/* All that it gets, as "NAME=value". PATH is taken from here. */
	std::vector<std::string>	environment;

	/* Zero for no limit. */
	std::chrono::milliseconds	timeout{0};

	/* Between asking a program to end and ending it. */
	std::chrono::milliseconds	grace{3000};

	/* Of the standard output. */
	std::size_t			max_output = 16u << 20;

	/* Gets each line that the program writes to its standard error. */
	std::function<void(const std::string &)>	on_error_line;

	/* Asked a few times a second; an error ends the program. */
	std::function<error(void)>	watch;
};

struct process_result {
	/*
	 * What it exited with, or 128 and the signal that ended it. -1 when
	 * the calling program ignores SIGCHLD: then nobody learns it.
	 */
	int		status = -1;

	std::string	output;

	/* The standard error, of which a long one lacks the beginning. */
	std::string	errors;
};

/*
 * Returns when the program has ended, and nothing that it started in its
 * process group is left. It is no error of this function when the program
 * reports one in its status.
 *
 * The program reads nothing, and inherits neither open files nor ignored or
 * blocked signals.
 */
error run_process(const process_request &req, process_result *out);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__UTIL__PROCESS__HPP */
