/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The C API used from C. test_capi.cpp runs this with a client that
 * answers from memory.
 */
#include <libsocial/libsocial.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)							\
	do {								\
		if (!(cond)) {						\
			fprintf(stderr, "%s:%d: %s\n", __FILE__,	\
				__LINE__, #cond);			\
			return 1;					\
		}							\
	} while (0)

int check_capi(struct libsocial_client *client, const char *directory);

int check_capi(struct libsocial_client *client, const char *directory)
{
	const char *link = "https://www.instagram.com/p/ExampleCod1/";
	struct libsocial_post *post = (void *)client;
	struct libsocial_files *files = (void *)client;

	CHECK(!strcmp(libsocial_client_error(client), ""));
	CHECK(libsocial_platform_of(link) == LIBSOCIAL_PLATFORM_INSTAGRAM);
	CHECK(libsocial_platform_of("x") == LIBSOCIAL_PLATFORM_UNKNOWN);
	CHECK(libsocial_platform_of(NULL) == LIBSOCIAL_PLATFORM_UNKNOWN);
	CHECK(!strcmp(libsocial_platform_name(2), "instagram"));
	CHECK(!strcmp(libsocial_platform_name(-1), "unknown"));
	CHECK(!strcmp(libsocial_strerror(LIBSOCIAL_ERR_TIMED_OUT),
		      "timed out"));
	CHECK(!strcmp(libsocial_strerror(-1), "unknown error"));

	CHECK(libsocial_fetch(client, "x", &post) ==
	      LIBSOCIAL_ERR_INVALID_URL);
	CHECK(!post);
	CHECK(strlen(libsocial_client_error(client)) > 0);
	CHECK(libsocial_fetch(client, NULL, &post) ==
	      LIBSOCIAL_ERR_INVALID_ARGUMENT);
	CHECK(libsocial_fetch(client, link, NULL) ==
	      LIBSOCIAL_ERR_INVALID_ARGUMENT);

	CHECK(libsocial_fetch(client, link, &post) == LIBSOCIAL_OK);
	CHECK(libsocial_post_platform(post) == LIBSOCIAL_PLATFORM_INSTAGRAM);
	CHECK(!strcmp(libsocial_post_id(post), "ExampleCod1"));
	CHECK(!strcmp(libsocial_post_url(post), link));
	CHECK(!strcmp(libsocial_post_source_url(post), link));
	CHECK(!strcmp(libsocial_post_title(post), ""));
	CHECK(!strncmp(libsocial_post_text(post), "Line one", 8));
	CHECK(libsocial_post_created_at(post) == 1700000000);
	CHECK(!strcmp(libsocial_post_author_id(post), "3000000001"));
	CHECK(!strcmp(libsocial_post_author_username(post), "example.owner"));
	CHECK(!strcmp(libsocial_post_author_name(post), "Example Owner"));
	CHECK(strstr(libsocial_post_author_url(post), "/example.owner/"));
	CHECK(libsocial_post_is_complete(post));
	CHECK(!strcmp(libsocial_post_missing(post), ""));
	CHECK(libsocial_post_media_count(post) == 3);
	CHECK(libsocial_post_media_type(post, 0) == LIBSOCIAL_MEDIA_PHOTO);
	CHECK(libsocial_post_media_type(post, 1) == LIBSOCIAL_MEDIA_VIDEO);
	CHECK(!strcmp(libsocial_post_media_id(post, 0), "11"));
	CHECK(strstr(libsocial_post_media_url(post, 0), "cdninstagram"));
	CHECK(libsocial_post_media_width(post, 0) == 3000);
	CHECK(libsocial_post_media_height(post, 0) == 4000);
	CHECK(strlen(libsocial_post_media_description(post, 0)) > 0);
	CHECK(libsocial_post_media_type(post, 3) == LIBSOCIAL_MEDIA_NONE);
	CHECK(!strcmp(libsocial_post_media_url(post, 3), ""));
	CHECK(libsocial_post_media_width(post, 3) == 0);

	CHECK(!strcmp(libsocial_post_media_sound_url(post, 1), ""));
	CHECK(!strcmp(libsocial_post_media_sound_url(post, 9), ""));
	CHECK(libsocial_post_link_count(post) == 0);
	CHECK(!strcmp(libsocial_post_link_url(post, 0), ""));
	CHECK(!strcmp(libsocial_post_link_title(post, 0), ""));
	CHECK(!libsocial_post_shared(post));

	CHECK(libsocial_save(client, post, directory, 1u << 9, &files) ==
	      LIBSOCIAL_ERR_INVALID_ARGUMENT);
	CHECK(!files);
	CHECK(libsocial_save(client, NULL, directory, 0, &files) ==
	      LIBSOCIAL_ERR_INVALID_ARGUMENT);
	CHECK(libsocial_save(client, post, directory, 0, &files) == 0);
	CHECK(libsocial_files_count(files) == 5);
	CHECK(strstr(libsocial_files_path(files, 0),
		     "/instagram-ExampleCod1-1.jpg"));
	CHECK(strstr(libsocial_files_path(files, 3), ".txt"));
	CHECK(strstr(libsocial_files_path(files, 4), ".json"));
	CHECK(!strcmp(libsocial_files_path(files, 5), ""));
	libsocial_files_free(files);

	CHECK(libsocial_save(client, post, directory, 0, NULL) ==
	      LIBSOCIAL_ERR_ALREADY_EXISTS);
	CHECK(libsocial_save(client, post, directory,
			     LIBSOCIAL_SAVE_OVERWRITE, NULL) == 0);

	CHECK(libsocial_client_set_max_media_size(client, 3) == 0);
	CHECK(libsocial_save(client, post, directory,
			     LIBSOCIAL_SAVE_OVERWRITE, NULL) ==
	      LIBSOCIAL_ERR_TOO_LARGE);
	CHECK(libsocial_client_set_user_agent(client, "a\nb") == 0);
	CHECK(libsocial_save(client, post, directory,
			     LIBSOCIAL_SAVE_OVERWRITE, NULL) ==
	      LIBSOCIAL_ERR_INVALID_ARGUMENT);
	CHECK(libsocial_client_set_largest_video(client, 1) == 0);
	CHECK(libsocial_client_set_find_username(client, 1) == 0);
	CHECK(libsocial_client_set_request_interval(client, 5) == 0);
	CHECK(libsocial_client_set_user_agent(client, NULL) == 0);
	CHECK(libsocial_client_platform_of(client, link) ==
	      LIBSOCIAL_PLATFORM_INSTAGRAM);
	CHECK(libsocial_client_platform_of(client, NULL) ==
	      LIBSOCIAL_PLATFORM_UNKNOWN);
	CHECK(libsocial_has_http_backend(LIBSOCIAL_HTTP_CURL) == 1);
	CHECK(libsocial_client_set_http_backend(client,
						LIBSOCIAL_HTTP_CURL) == 0);
	CHECK(libsocial_has_http_backend(99) == 0);
	CHECK(libsocial_client_set_http_backend(client, 99) ==
	      LIBSOCIAL_ERR_INVALID_ARGUMENT);
	libsocial_post_free(post);

	libsocial_post_free(NULL);
	libsocial_files_free(NULL);
	libsocial_client_free(NULL);
	CHECK(libsocial_client_new(NULL) == LIBSOCIAL_ERR_INVALID_ARGUMENT);
	return 0;
}
