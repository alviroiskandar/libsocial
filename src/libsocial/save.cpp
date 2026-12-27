// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/media/mp4_join.hpp>
#include <libsocial/save.hpp>
#include <libsocial/util/file_type.hpp>
#include <libsocial/util/json_writer.hpp>
#include <libsocial/util/time.hpp>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <random>

namespace libsocial {

/* Follows the post's ID in the names of what it shares. */
static const char kShared[] = "-shared";

static error io_error(const std::string &what, int err)
{
	return error(errc::io_failed, what + ": " + std::strerror(err));
}

static bool is_digit(char c)
{
	return c >= '0' && c <= '9';
}

namespace {

/*
 * A file under a temporary name, which is gone again unless the file is
 * published under its own.
 */
class temporary_file : public http_sink {
public:
	explicit temporary_file(const std::string &directory) :
		directory_(directory)
	{
	}

	~temporary_file(void) override
	{
		if (fd_ >= 0)
			close(fd_);
		if (!path_.empty())
			unlink(path_.c_str());
	}

	temporary_file(const temporary_file &) = delete;
	temporary_file &operator=(const temporary_file &) = delete;

	error open(void);

	/* Takes a file that another program has made, in place of open(). */
	error adopt(const std::string &path);
	error write(const char *data, std::size_t size) override;

	/* Makes sure that the file is on the disk. */
	error finish(std::int64_t modified);
	error publish(const std::string &path, bool overwrite);

	const std::string &path(void) const { return path_; }
	const std::string &start(void) const { return start_; }
	std::uint64_t size(void) const { return size_; }

private:
	const std::string	directory_;
	std::string		path_;
	std::string		start_;	/* the first bytes */
	std::uint64_t		size_ = 0;
	int			fd_ = -1;
};

/* A directory of the same kind, gone again with all that is in it. */
class temporary_directory {
public:
	temporary_directory(void) = default;

	~temporary_directory(void)
	{
		std::error_code ignored;

		if (!path_.empty())
			std::filesystem::remove_all(path_, ignored);
	}

	temporary_directory(const temporary_directory &) = delete;
	temporary_directory &operator=(const temporary_directory &) = delete;

	error make(const std::string &parent);

	const std::string &path(void) const { return path_; }

private:
	std::string	path_;
};

struct media_file {
	/* Where the file is until it is published, if not beside it. */
	std::unique_ptr<temporary_directory>	directory;

	std::unique_ptr<temporary_file>	file;
	const file_type			*type;
	std::string			name;
};

} /* namespace */

static std::string temporary_name(const std::string &directory)
{
	std::random_device random;

	return directory + "/.libsocial-" + std::to_string(random()) + ".part";
}

error temporary_directory::make(const std::string &parent)
{
	int err = EEXIST;

	for (int attempt = 0; attempt < 16 && err == EEXIST; attempt++) {
		const std::string path = temporary_name(parent);

		if (mkdir(path.c_str(), 0700) == 0) {
			path_ = path;
			return error();
		}
		err = errno;
	}
	return io_error("cannot create a directory in " + parent, err);
}

/* Not mkstemp(): its files are the owner's alone, whatever the umask. */
error temporary_file::open(void)
{
	int err = EEXIST;

	for (int attempt = 0; attempt < 16 && err == EEXIST; attempt++) {
		const std::string path = temporary_name(directory_);

		fd_ = ::open(path.c_str(),
			     O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
		if (fd_ >= 0) {
			path_ = path;
			return error();
		}
		err = errno;
	}
	return io_error("cannot create a file in " + directory_, err);
}

error temporary_file::adopt(const std::string &path)
{
	char start[kFileTypeBytes];
	struct stat st;

	fd_ = ::open(path.c_str(), O_RDWR | O_NOFOLLOW | O_CLOEXEC);
	if (fd_ < 0 || fstat(fd_, &st) != 0)
		return io_error("cannot open " + path, errno);
	if (!S_ISREG(st.st_mode))
		return error(errc::io_failed, path + " is no file");

	const ssize_t n = pread(fd_, start, sizeof(start), 0);

	if (n < 0)
		return io_error("cannot read " + path, errno);
	path_ = path;
	start_.assign(start, static_cast<std::size_t>(n));
	size_ = static_cast<std::uint64_t>(st.st_size);
	return error();
}

error temporary_file::write(const char *data, std::size_t size)
{
	if (start_.size() < kFileTypeBytes)
		start_.append(data, std::min(size, kFileTypeBytes -
					     start_.size()));
	size_ += size;
	while (size > 0) {
		const ssize_t n = ::write(fd_, data, size);

		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0)
			return io_error("cannot write to " + directory_,
					errno);
		data += n;
		size -= static_cast<std::size_t>(n);
	}
	return error();
}

error temporary_file::finish(std::int64_t modified)
{
	int err = 0;

	if (modified > 0) {
		const timespec at = { static_cast<time_t>(modified), 0 };
		const timespec times[2] = { at, at };

		/* A file with today's date is still the file. */
		(void)futimens(fd_, times);
	}
	if (fsync(fd_) != 0 && errno != EINVAL)
		err = errno;
	if (close(fd_) != 0 && err == 0)
		err = errno;
	fd_ = -1;
	return err ? io_error("cannot write to " + directory_, err) : error();
}

/*
 * rename() replaces what is there, and link() does not. Where the file
 * system has no links, looking first has to do.
 */
error temporary_file::publish(const std::string &path, bool overwrite)
{
	if (!overwrite) {
		struct stat st;

		if (link(path_.c_str(), path.c_str()) == 0) {
			unlink(path_.c_str());
			path_.clear();
			return error();
		}
		if (errno == EEXIST || lstat(path.c_str(), &st) == 0)
			return error(errc::already_exists,
				     path + " exists already");
	}
	if (rename(path_.c_str(), path.c_str()) != 0)
		return io_error("cannot create " + path, errno);
	path_.clear();
	return error();
}

/* Whether "name" is one that a post saved as "stem" may have. */
static bool belongs_to(const std::string &name, const std::string &stem)
{
	if (name.compare(0, stem.size(), stem) != 0)
		return false;

	std::string rest = name.substr(stem.size());

	if (rest.compare(0, sizeof(kShared) - 1, kShared) == 0)
		rest.erase(0, sizeof(kShared) - 1);
	if (rest == ".json" || rest == ".txt")
		return true;

	const std::size_t dot = rest.find('.');

	return rest[0] == '-' && dot != std::string::npos && dot > 1 &&
	       std::all_of(rest.begin() + 1,
			   rest.begin() + static_cast<std::ptrdiff_t>(dot),
			   is_digit);
}

/* Before anything is downloaded; publish() checks once more. */
static error check_directory(const std::string &directory,
			     const std::string &stem, bool overwrite)
{
	std::unique_ptr<DIR, int (*)(DIR *)> dir(opendir(directory.c_str()),
						 closedir);

	if (!dir)
		return io_error("cannot open the directory " + directory,
				errno);
	if (overwrite)
		return error();
	while (const dirent *entry = readdir(dir.get())) {
		if (belongs_to(entry->d_name, stem))
			return error(errc::already_exists, directory + "/" +
				     entry->d_name + " exists already");
	}
	return error();
}

static bool is_safe_id(const std::string &id)
{
	return !id.empty() && id.size() <= 128 &&
	       std::all_of(id.begin(), id.end(), [](char c) {
		return is_digit(c) || (c >= 'a' && c <= 'z') ||
		       (c >= 'A' && c <= 'Z') || c == '-' || c == '_';
	});
}

/* Downloads into a new temporary file. */
static error download_file(const platform_module &m, const call_context &ctx,
			   const std::string &address, std::int64_t *modified,
			   temporary_file *out)
{
	http_response res;
	url u;

	if (!url::parse(address, &u))
		return error(errc::invalid_argument,
			     "a media item without a valid address");
	if (error e = out->open())
		return e;
	if (error e = ctx.http.download(u, ctx.headers, [&](const url &to) {
		return m.check_media(to);
	}, *out, &res))
		return e;

	const file_type *type = detect_file_type(out->start());

	if (!type || type->sound)
		return error(errc::layout_changed, "https://" + u.host() +
			     u.path() + " is neither a photo nor a video");
	if (const std::string *date = res.header("Last-Modified"))
		parse_http_date(*date, modified);
	return error();
}

/* Has the platform's module download it with a program of its own. */
static error download_apart(const platform_module &m, const call_context &ctx,
			    const media_item &item,
			    const std::string &directory, media_file *out)
{
	std::string path;

	out->directory = std::make_unique<temporary_directory>();
	out->file = std::make_unique<temporary_file>(directory);
	if (error e = out->directory->make(directory))
		return e;
	if (error e = m.download(ctx, item, out->directory->path(), &path))
		return e;
	if (error e = out->file->adopt(path))
		return e;
	if (out->file->size() > ctx.options.max_media_size)
		return error(errc::too_large, "a file of " +
			     std::to_string(out->file->size()) + " bytes");
	out->type = detect_file_type(out->file->start());
	if (item.type == media_type::audio)
		out->type = sound_type(out->type);
	if (!out->type)
		return error(errc::program_failed, "the file that was made "
			     "for " + item.id + " is of an unknown type");
	return out->file->finish(0);
}

static error download(const platform_module &m, const call_context &ctx,
		      const media_item &item, const std::string &directory,
		      media_file *out)
{
	std::int64_t modified = 0, ignored = 0;

	if (m.needs_ytdlp())
		return download_apart(m, ctx, item, directory, out);
	out->file = std::make_unique<temporary_file>(directory);
	if (item.sound_url.empty()) {
		if (error e = download_file(m, ctx, item.url,
					    &modified, out->file.get()))
			return e;
	} else {
		temporary_file picture(directory), sound(directory);

		if (error e = download_file(m, ctx, item.url,
					    &modified, &picture))
			return e;
		if (error e = download_file(m, ctx, item.sound_url,
					    &ignored, &sound))
			return e;
		if (error e = out->file->open())
			return e;
		if (error e = join_mp4(picture.path(), sound.path(),
				       *out->file))
			return e;
	}
	out->type = detect_file_type(out->file->start());
	return out->file->finish(modified);
}

namespace {

/* Writes the fields of an object that are known. */
class object_writer {
public:
	explicit object_writer(std::string indent) :
		indent_(std::move(indent))
	{
	}

	void raw(const char *name, const std::string &json)
	{
		out_ += out_.empty() ? "{\n" : ",\n";
		out_ += indent_ + "  " + json_quote(name) + ": " + json;
	}

	void text(const char *name, const std::string &value)
	{
		if (!value.empty())
			raw(name, json_quote(value));
	}

	void number(const char *name, std::uint64_t value)
	{
		if (value != 0)
			raw(name, std::to_string(value));
	}

	std::string str(void) const
	{
		return out_.empty() ? "{}" : out_ + "\n" + indent_ + "}";
	}

private:
	const std::string	indent_;
	std::string		out_;
};

/* The files of a post, or of the one that it shares. */
struct post_files {
	const post			&p;
	const std::string		stem;
	std::vector<media_file>		media;
	std::unique_ptr<temporary_file>	text;	/* none without a text */
};

} /* namespace */

static const char *name_of(media_type t)
{
	switch (t) {
	case media_type::video:
		return "video";
	case media_type::audio:
		return "audio";
	default:
		return "photo";
	}
}

/* The object of a post in the metadata, "in" being its indentation. */
static object_writer describe(const platform_module &m,
			      const post_files &files, const std::string &in)
{
	object_writer o(in), author(in + "  ");
	const std::string deeper = in + "    ";
	const post &p = files.p;
	std::string media, links;

	author.text("id", p.author.id);
	author.text("username", p.author.username);
	author.text("name", p.author.name);
	author.text("url", p.author.url);

	for (std::size_t i = 0; i < files.media.size(); i++) {
		const media_file &file = files.media[i];
		const media_item &item = p.media[i];
		object_writer f(deeper);

		f.text("file", file.name);
		f.text("type", name_of(item.type));
		f.text("mime_type", file.type->mime_type);
		f.number("size", file.file->size());
		f.number("width", static_cast<std::uint64_t>(item.width));
		f.number("height", static_cast<std::uint64_t>(item.height));
		f.text("id", item.id);
		f.text("description", item.description);
		media += (i ? ",\n" : "\n") + deeper + f.str();
	}

	o.text("platform", m.name());
	o.text("id", p.id);
	o.text("url", p.url);
	o.text("source_url", p.source_url);
	o.raw("author", author.str());
	o.text("title", p.title);
	o.text("text", p.text);
	if (p.created_at != 0)
		o.text("created_at", format_time(p.created_at));
	o.raw("complete", p.complete ? "true" : "false");
	o.text("missing", p.missing);
	for (const post_link &l : p.links) {
		object_writer f(deeper);

		f.text("url", l.url);
		f.text("title", l.title);
		links += (links.empty() ? "\n" : ",\n") + deeper + f.str();
	}
	if (!links.empty())
		o.raw("links", "[" + links + "\n" + in + "  ]");
	o.raw("media", media.empty() ? "[]" : "[" + media + "\n" + in + "  ]");
	return o;
}

static error write_file(temporary_file *f, const std::string &content)
{
	if (error e = f->open())
		return e;
	if (error e = f->write(content.data(), content.size()))
		return e;
	return f->finish(0);
}

/* Downloads the media and writes the text, all under temporary names. */
static error collect(const platform_module &m, const call_context &ctx,
		     const std::string &directory, post_files *files)
{
	const post &p = files->p;

	files->media.resize(p.media.size());
	for (std::size_t i = 0; i < p.media.size(); i++) {
		media_file &file = files->media[i];

		if (error e = download(m, ctx, p.media[i], directory, &file))
			return e;
		file.name = files->stem + "-" + std::to_string(i + 1) + "." +
			file.type->extension;
	}
	if (p.text.empty())
		return error();
	files->text = std::make_unique<temporary_file>(directory);
	return write_file(files->text.get(), p.text + "\n");
}

error save_post(const platform_module &m, const call_context &ctx,
		const post &p, const std::string &directory,
		const save_options &options, saved_files *out)
{
	const std::string stem = std::string(m.name()) + "-" + p.id;
	post_files own = { p, stem, {}, nullptr };
	post_files shared = { p.shared ? *p.shared : p, stem + kShared, {},
			      nullptr };
	std::vector<std::string> published;
	temporary_file json(directory);
	saved_files done;

	if (!is_safe_id(p.id))
		return error(errc::invalid_argument,
			     "the post has no ID that can be a file name");
	if (error e = check_directory(directory, stem, options.overwrite))
		return e;
	if (error e = collect(m, ctx, directory, &own))
		return e;

	object_writer about = describe(m, own, "");

	if (p.shared) {
		if (error e = collect(m, ctx, directory, &shared))
			return e;
		about.raw("shared", describe(m, shared, "  ").str());
	}
	about.text("saved_by", "libsocial " LIBSOCIAL_VERSION_STRING);
	if (error e = write_file(&json, about.str() + "\n"))
		return e;

	/* All is there; from here on only names are given. */
	auto publish = [&](temporary_file *f, const std::string &name,
			   std::string *path) {
		*path = directory + "/" + name;

		error e = f->publish(*path, options.overwrite);

		if (!e)
			published.push_back(*path);
		return e;
	};
	auto publish_files = [&](post_files *f, std::vector<std::string> *media,
				 std::string *text) {
		media->resize(f->media.size());
		for (std::size_t i = 0; i < f->media.size(); i++) {
			if (error e = publish(f->media[i].file.get(),
					      f->media[i].name, &(*media)[i]))
				return e;
		}
		return f->text ? publish(f->text.get(), f->stem + ".txt",
					 text) : error();
	};
	auto publish_all = [&]() {
		if (error e = publish_files(&own, &done.media, &done.text))
			return e;
		if (error e = publish_files(&shared, &done.shared_media,
					    &done.shared_text))
			return e;
		return publish(&json, stem + ".json", &done.metadata);
	};

	if (error e = publish_all()) {
		/* What replaced older files is better than nothing. */
		for (const std::string &path : published) {
			if (!options.overwrite)
				unlink(path.c_str());
		}
		return e;
	}
	if (out)
		*out = std::move(done);
	return error();
}

} /* namespace libsocial */
