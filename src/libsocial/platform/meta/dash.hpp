// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The manifests (MPEG-DASH) that Facebook, Instagram and Threads have for
 * a video, beside the address of a complete file.
 */
#ifndef LIBSOCIAL__PLATFORM__META__DASH__HPP
#define LIBSOCIAL__PLATFORM__META__DASH__HPP

#include <libsocial/libsocial.hpp>

#include <string_view>

namespace libsocial {

/*
 * The complete files have at most this many pixels on the shorter side,
 * and no page says how many exactly.
 */
constexpr int kMetaCompleteSize = 720;

/*
 * Points the item to the largest picture and to the sound, if there are
 * both and the picture is larger than a complete file can be. Otherwise
 * the item stays as it is.
 */
void use_larger_video(std::string_view manifest, media_item *item);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__META__DASH__HPP */
