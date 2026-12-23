// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Finding things in the JSON of a platform's page. Fields are named by
 * JSON pointers, "/owner/name", relative to an object. Strings and
 * objects refer to the document, which has to outlive them.
 */
#ifndef LIBSOCIAL__UTIL__JSON__HPP
#define LIBSOCIAL__UTIL__JSON__HPP

#include <simdjson.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace libsocial {

using json_object = simdjson::dom::object;
using json_array = simdjson::dom::array;

class json_document {
public:
	/* False when the text is not JSON, or nested absurdly deep. */
	bool parse(std::string_view text);

	/*
	 * The first object that is accepted, in the order of the text;
	 * an object comes before those inside it.
	 */
	bool find(const std::function<bool(const json_object &)> &accept,
		  json_object *out) const;

private:
	simdjson::dom::parser	parser_;
	simdjson::dom::element	root_;
};

/*
 * Each is false when the field is missing or of another type, and leaves
 * "out" as it was. An object or array that was never set must not be used,
 * not even to find it empty.
 */
bool json_get(const json_object &o, std::string_view pointer,
	      std::string *out);
bool json_get(const json_object &o, std::string_view pointer,
	      std::int64_t *out);
bool json_get(const json_object &o, std::string_view pointer,
	      json_object *out);
bool json_get(const json_object &o, std::string_view pointer,
	      json_array *out);

/* The field as a string, or an empty one. */
std::string json_string(const json_object &o, std::string_view pointer);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__UTIL__JSON__HPP */
