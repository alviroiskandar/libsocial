/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Shows a post, and saves it when a directory is given:
 *
 *	fetch <link> [<directory>]
 */
#include <libsocial/libsocial.h>

#include <stdio.h>

static const char *kind(int type)
{
	return type == LIBSOCIAL_MEDIA_VIDEO ? "video" :
		type == LIBSOCIAL_MEDIA_AUDIO ? "audio" : "photo";
}

static void show(const struct libsocial_post *post)
{
	const struct libsocial_post *shared = libsocial_post_shared(post);
	size_t i;

	printf("%s\n%s (%s)\n\n", libsocial_post_url(post),
	       libsocial_post_author_name(post),
	       libsocial_post_author_username(post));
	if (*libsocial_post_title(post))
		printf("%s\n\n", libsocial_post_title(post));
	printf("%s\n", libsocial_post_text(post));
	for (i = 0; i < libsocial_post_media_count(post); i++)
		printf("%s: %s\n", kind(libsocial_post_media_type(post, i)),
		       libsocial_post_media_url(post, i));
	for (i = 0; i < libsocial_post_link_count(post); i++)
		printf("link: %s\n", libsocial_post_link_url(post, i));
	if (!libsocial_post_is_complete(post))
		printf("Not complete, it lacks: %s\n",
		       libsocial_post_missing(post));
	if (shared) {
		printf("\nIt shares:\n");
		show(shared);
	}
}

int main(int argc, char **argv)
{
	struct libsocial_client *client = NULL;
	struct libsocial_files *files = NULL;
	struct libsocial_post *post = NULL;
	size_t i;
	int err;

	if (argc != 2 && argc != 3) {
		fprintf(stderr, "usage: %s <link> [<directory>]\n", argv[0]);
		return 2;
	}
	err = libsocial_client_new(&client);
	if (err) {
		fprintf(stderr, "%s\n", libsocial_strerror(err));
		return 1;
	}

	err = libsocial_fetch(client, argv[1], &post);
	if (!err)
		show(post);
	if (!err && argc == 3) {
		err = libsocial_save(client, post, argv[2], 0, &files);
		if (!err) {
			for (i = 0; i < libsocial_files_count(files); i++)
				printf("saved %s\n",
				       libsocial_files_path(files, i));
		}
	}
	if (err)
		fprintf(stderr, "%s\n", libsocial_client_error(client));

	libsocial_files_free(files);
	libsocial_post_free(post);
	libsocial_client_free(client);
	return err ? 1 : 0;
}
