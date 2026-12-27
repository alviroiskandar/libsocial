// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Shows a post, and saves it when a directory is given:
 *
 *	fetch <link> [<directory>]
 */
#include <libsocial/libsocial.hpp>

#include <iostream>

static const char *kind(libsocial::media_type type)
{
	return type == libsocial::media_type::video ? "video" :
		type == libsocial::media_type::audio ? "audio" : "photo";
}

static void show(const libsocial::post &post)
{
	std::cout << post.url << "\n" << post.author.name << " ("
		  << post.author.username << ")\n\n";
	if (!post.title.empty())
		std::cout << post.title << "\n\n";
	std::cout << post.text << "\n";
	for (const libsocial::media_item &m : post.media)
		std::cout << kind(m.type) << ": " << m.url << "\n";
	for (const libsocial::post_link &l : post.links)
		std::cout << "link: " << l.url << "\n";
	if (!post.complete)
		std::cout << "Not complete, it lacks: " << post.missing
			  << "\n";
	if (post.shared) {
		std::cout << "\nIt shares:\n";
		show(*post.shared);
	}
}

int main(int argc, char **argv)
{
	libsocial::client client;
	libsocial::post post;

	if (argc != 2 && argc != 3) {
		std::cerr << "usage: " << argv[0] << " <link> [<directory>]\n";
		return 2;
	}
	if (libsocial::error e = client.fetch(argv[1], &post)) {
		std::cerr << e.message() << "\n";
		return 1;
	}

	show(post);
	if (argc == 3) {
		libsocial::saved_files files;

		if (libsocial::error e = client.save(post, argv[2], {},
						     &files)) {
			std::cerr << e.message() << "\n";
			return 1;
		}
		for (const std::string &path : files.media)
			std::cout << "saved " << path << "\n";
		if (!files.text.empty())
			std::cout << "saved " << files.text << "\n";
		for (const std::string &path : files.shared_media)
			std::cout << "saved " << path << "\n";
		if (!files.shared_text.empty())
			std::cout << "saved " << files.shared_text << "\n";
		std::cout << "saved " << files.metadata << "\n";
	}
	return 0;
}
