// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The libcurl backend: one exchange per call. libcurl's own redirects,
 * cookies and retries stay off; those are the fetcher's business.
 */
#include <libsocial/http.hpp>

#include <curl/curl.h>

#include <exception>
#include <mutex>

namespace libsocial {

namespace {

/* What the callbacks need during a transfer. */
struct transfer {
	CURL			*handle;
	http_sink		*body;
	http_response		*res;
	error			failure;
	std::exception_ptr	thrown;
};

class curl_http_client : public http_client {
public:
	explicit curl_http_client(CURL *handle) : handle_(handle) {}
	~curl_http_client(void) override { curl_easy_cleanup(handle_); }

	curl_http_client(const curl_http_client &) = delete;
	curl_http_client &operator=(const curl_http_client &) = delete;

	error send(const http_request &req, http_sink &body,
		   http_response *res) override;

private:
	/* Kept, and its open connections with it. */
	CURL	*handle_;
};

} /* namespace */

/*
 * libcurl calls these from C, which no exception may pass through: it is
 * kept, the transfer ended, and thrown again by send().
 */
static std::size_t on_header(char *data, std::size_t, std::size_t size,
			     void *arg)
{
	transfer *t = static_cast<transfer *>(arg);
	const std::string_view line(data, size);

	try {
		/*
		 * A status line begins an answer. An interim one, such as
		 * "103 Early Hints", comes before the one that counts.
		 */
		if (line.substr(0, 5) == "HTTP/") {
			long status = 0;

			curl_easy_getinfo(t->handle, CURLINFO_RESPONSE_CODE,
					  &status);
			t->res->status = static_cast<int>(status);
			t->res->headers.clear();
			return size;
		}

		const std::size_t colon = line.find(':');
		const char *const kSpaces = " \t\r\n";

		if (colon == std::string_view::npos)
			return size;

		std::string_view value = line.substr(colon + 1);
		const std::size_t start = value.find_first_not_of(kSpaces);

		value = start == std::string_view::npos ? "" :
			value.substr(start, value.find_last_not_of(kSpaces) -
				     start + 1);
		t->res->headers.push_back({ std::string(line.substr(0, colon)),
					    std::string(value) });
	} catch (...) {
		t->thrown = std::current_exception();
		return 0;
	}
	return size;
}

static std::size_t on_body(char *data, std::size_t, std::size_t size,
			   void *arg)
{
	transfer *t = static_cast<transfer *>(arg);

	try {
		t->failure = t->body->write(data, size);
	} catch (...) {
		t->thrown = std::current_exception();
		return 0;
	}
	/* Any other number than "size" ends the transfer. */
	return t->failure ? 0 : size;
}

static errc code_of(CURLcode rc)
{
	switch (rc) {
	case CURLE_OPERATION_TIMEDOUT:
		return errc::timed_out;
	case CURLE_PEER_FAILED_VERIFICATION:
	case CURLE_SSL_CONNECT_ERROR:
	case CURLE_SSL_CACERT_BADFILE:
	case CURLE_SSL_ISSUER_ERROR:
	case CURLE_SSL_CIPHER:
		return errc::tls_failed;
	case CURLE_URL_MALFORMAT:
	case CURLE_UNSUPPORTED_PROTOCOL:
		return errc::invalid_url;
	case CURLE_OUT_OF_MEMORY:
	case CURLE_FAILED_INIT:
		return errc::internal;
	default:
		return errc::network_failed;
	}
}

error curl_http_client::send(const http_request &req, http_sink &body,
			     http_response *res)
{
	transfer t = { handle_, &body, res, error(), nullptr };
	char detail[CURL_ERROR_SIZE] = "";
	std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)>
		headers(nullptr, curl_slist_free_all);

	*res = http_response();
	for (const http_header &h : req.headers) {
		/* "Name;" is how libcurl sends a header without a value. */
		const std::string line = h.value.empty() ? h.name + ";" :
			h.name + ": " + h.value;
		curl_slist *more = curl_slist_append(headers.get(),
						     line.c_str());

		if (!more)
			return error(errc::internal, "out of memory");
		headers.release();
		headers.reset(more);
	}

	/* Forgets all options of the request before, but no connection. */
	curl_easy_reset(handle_);
	curl_easy_setopt(handle_, CURLOPT_URL, req.url.c_str());
	curl_easy_setopt(handle_, CURLOPT_HTTPHEADER, headers.get());
	if (req.method == http_method::post) {
		curl_easy_setopt(handle_, CURLOPT_POST, 1L);
		curl_easy_setopt(handle_, CURLOPT_POSTFIELDSIZE_LARGE,
				 static_cast<curl_off_t>(req.body.size()));
		curl_easy_setopt(handle_, CURLOPT_POSTFIELDS,
				 req.body.c_str());
	}
#if LIBCURL_VERSION_NUM >= 0x075500
	curl_easy_setopt(handle_, CURLOPT_PROTOCOLS_STR, "http,https");
#else
	curl_easy_setopt(handle_, CURLOPT_PROTOCOLS,
			 static_cast<long>(CURLPROTO_HTTP | CURLPROTO_HTTPS));
#endif
	/* Every encoding that this libcurl can undo. */
	curl_easy_setopt(handle_, CURLOPT_ACCEPT_ENCODING, "");
	/* Timeouts must not use signals, which are the program's. */
	curl_easy_setopt(handle_, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(handle_, CURLOPT_SUPPRESS_CONNECT_HEADERS, 1L);
	curl_easy_setopt(handle_, CURLOPT_ERRORBUFFER, detail);
	curl_easy_setopt(handle_, CURLOPT_HEADERFUNCTION, on_header);
	curl_easy_setopt(handle_, CURLOPT_HEADERDATA, &t);
	curl_easy_setopt(handle_, CURLOPT_WRITEFUNCTION, on_body);
	curl_easy_setopt(handle_, CURLOPT_WRITEDATA, &t);
	if (req.connect_timeout.count() > 0)
		curl_easy_setopt(handle_, CURLOPT_CONNECTTIMEOUT_MS,
				 static_cast<long>(
					req.connect_timeout.count()));
	if (req.total_timeout.count() > 0)
		curl_easy_setopt(handle_, CURLOPT_TIMEOUT_MS,
				 static_cast<long>(req.total_timeout.count()));
	if (req.stall_timeout.count() > 0) {
		/* Whole seconds, at least one. */
		curl_easy_setopt(handle_, CURLOPT_LOW_SPEED_LIMIT, 1L);
		curl_easy_setopt(handle_, CURLOPT_LOW_SPEED_TIME,
				 static_cast<long>(
					(req.stall_timeout.count() + 999) /
					1000));
	}

	const CURLcode rc = curl_easy_perform(handle_);

	/* They point into this function or the request. */
	curl_easy_setopt(handle_, CURLOPT_POSTFIELDS, nullptr);
	curl_easy_setopt(handle_, CURLOPT_ERRORBUFFER, nullptr);
	curl_easy_setopt(handle_, CURLOPT_HTTPHEADER, nullptr);

	if (t.thrown)
		std::rethrow_exception(t.thrown);
	if (t.failure)
		return t.failure;
	if (rc != CURLE_OK)
		return error(code_of(rc),
			     detail[0] ? detail : curl_easy_strerror(rc));
	return error();
}

std::unique_ptr<http_client> make_curl_http_client(void)
{
	/* Before 7.84 the global setup must not run twice at once. */
	static std::once_flag once;
	static CURLcode ready = CURLE_FAILED_INIT;

	std::call_once(once, [] {
		ready = curl_global_init(CURL_GLOBAL_DEFAULT);
	});
	if (ready != CURLE_OK)
		return nullptr;

	CURL *handle = curl_easy_init();

	if (!handle)
		return nullptr;
	return std::make_unique<curl_http_client>(handle);
}

} /* namespace libsocial */
