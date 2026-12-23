/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Prints the version of the library it runs with.
 */
#include <libsocial/version.h>

#include <stdio.h>

int main(void)
{
	puts(libsocial_version());
	return 0;
}
