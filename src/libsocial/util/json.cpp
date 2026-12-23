// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/json.hpp>

namespace libsocial {

/* Pages nest some fifty levels. This also bounds find_in()'s recursion. */
static const std::size_t kMaxDepth = 512;

bool json_document::parse(std::string_view text)
{
	if (parser_.allocate(text.size(), kMaxDepth) != simdjson::SUCCESS)
		return false;
	return parser_.parse(text.data(), text.size()).get(root_) ==
	       simdjson::SUCCESS;
}

static bool find_in(const simdjson::dom::element &e,
		    const std::function<bool(const json_object &)> &accept,
		    json_object *out)
{
	json_object o;
	json_array a;

	if (e.get(o) == simdjson::SUCCESS) {
		if (accept(o)) {
			*out = o;
			return true;
		}
		for (const auto &field : o) {
			if (find_in(field.value, accept, out))
				return true;
		}
	} else if (e.get(a) == simdjson::SUCCESS) {
		for (const auto &item : a) {
			if (find_in(item, accept, out))
				return true;
		}
	}
	return false;
}

bool json_document::find(
	const std::function<bool(const json_object &)> &accept,
	json_object *out) const
{
	return find_in(root_, accept, out);
}

template <typename T>
static bool get(const json_object &o, std::string_view pointer, T *out)
{
	return o.at_pointer(pointer).get(*out) == simdjson::SUCCESS;
}

bool json_get(const json_object &o, std::string_view pointer, std::string *out)
{
	std::string_view v;

	if (!get(o, pointer, &v))
		return false;
	*out = std::string(v);
	return true;
}

bool json_get(const json_object &o, std::string_view pointer,
	      std::int64_t *out)
{
	return get(o, pointer, out);
}

bool json_get(const json_object &o, std::string_view pointer, json_object *out)
{
	return get(o, pointer, out);
}

bool json_get(const json_object &o, std::string_view pointer, json_array *out)
{
	return get(o, pointer, out);
}

std::string json_string(const json_object &o, std::string_view pointer)
{
	std::string out;

	json_get(o, pointer, &out);
	return out;
}

} /* namespace libsocial */
