/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * LIBSOCIAL_API marks what libsocial.so exports. The library is compiled
 * with hidden visibility, so whatever lacks the mark stays inside.
 */
#ifndef LIBSOCIAL__EXPORT__H
#define LIBSOCIAL__EXPORT__H

#if defined(__GNUC__)
#define LIBSOCIAL_API __attribute__((__visibility__("default")))
#else
#define LIBSOCIAL_API
#endif

#endif /* #ifndef LIBSOCIAL__EXPORT__H */
