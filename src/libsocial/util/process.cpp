// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/process.hpp>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/prctl.h>
#include <sys/syscall.h>
#endif

#include <algorithm>
#include <cerrno>
#include <cstring>

namespace libsocial {

using steady = std::chrono::steady_clock;

/* What is kept of the standard error. */
static const std::size_t kMaxErrors = 64u << 10;

/* How often process_request::watch is asked. */
static const std::chrono::milliseconds kWatchInterval(200);

/*
 * How long to read on when the program has ended, but something that it
 * started still holds its output open.
 */
static const std::chrono::milliseconds kDrainTime(500);

namespace {

class descriptor {
public:
	descriptor(void) = default;
	~descriptor(void) { reset(); }

	descriptor(const descriptor &) = delete;
	descriptor &operator=(const descriptor &) = delete;

	/*
	 * Moves it out of the way of 0, 1 and 2, which are free when the
	 * calling program has closed them.
	 */
	bool set(int fd)
	{
		reset();
		fd_ = fd;
		if (fd_ >= 0 && fd_ <= 2) {
			fd_ = fcntl(fd, F_DUPFD_CLOEXEC, 3);
			close(fd);
		}
		return fd_ >= 0;
	}

	void reset(void)
	{
		if (fd_ >= 0)
			close(fd_);
		fd_ = -1;
	}

	int get(void) const { return fd_; }

private:
	int	fd_ = -1;
};

struct pipe_ends {
	descriptor	read;
	descriptor	write;
};

/* All that the new process needs, made before there is one. */
struct start_plan {
	const char	*path;
	char		*const *arguments;
	char		*const *environment;
	int		input;
	int		output;
	int		errors;
	int		failure;	/* where to write errno */
	int		last_descriptor;
	pid_t		parent;
};

/* The process, which is ended and waited for in any case. */
class child {
public:
	explicit child(std::chrono::milliseconds grace) : grace_(grace) {}
	~child(void) { stop(); }

	child(const child &) = delete;
	child &operator=(const child &) = delete;

	bool start(const start_plan &plan);

	/* Whether it has ended. It is still to be waited for then. */
	bool ended(void);

	/* Ends what is left of its group, and returns the status. */
	int finish(void);
	void stop(void);

private:
	const std::chrono::milliseconds	grace_;
	pid_t				pid_ = -1;
	bool				ended_ = false;
	bool				lost_ = false;
};

} /* namespace */

static bool make_pipe(pipe_ends *p)
{
	int fds[2];

#ifdef __APPLE__
	if (pipe(fds) != 0)
		return false;
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);
	fcntl(fds[1], F_SETFD, FD_CLOEXEC);
#else
	if (pipe2(fds, O_CLOEXEC) != 0)
		return false;
#endif

	const bool read = p->read.set(fds[0]);

	return p->write.set(fds[1]) && read;
}

/* Files that the calling program left open are not the other's business. */
static void close_on_exec(int last)
{
#ifdef SYS_close_range
	static const unsigned int kCloseOnExec = 1u << 2;

	if (syscall(SYS_close_range, 3u, ~0u, kCloseOnExec) == 0)
		return;
#endif
	for (int fd = 3; fd <= last; fd++)
		fcntl(fd, F_SETFD, FD_CLOEXEC);
}

/*
 * The new process until it becomes the program. Other threads may have held
 * locks when it was made, so that only functions which are safe in a signal
 * handler can be called here: nothing that takes memory.
 */
[[noreturn]] static void become(const start_plan &plan)
{
	struct sigaction action = {};
	sigset_t none;

	/* A group of its own, to be ended with all that it starts. */
	setpgid(0, 0);
#ifdef __linux__
	/* The terminal's ^C does not reach that group, but this does. */
	prctl(PR_SET_PDEATHSIG, SIGTERM);
	if (getppid() != plan.parent)
		_exit(127);
#endif
	action.sa_handler = SIG_DFL;
	for (int s = 1; s < NSIG; s++)
		sigaction(s, &action, nullptr);
	sigemptyset(&none);
	sigprocmask(SIG_SETMASK, &none, nullptr);

	if (dup2(plan.input, 0) >= 0 && dup2(plan.output, 1) >= 0 &&
	    dup2(plan.errors, 2) >= 0) {
		close_on_exec(plan.last_descriptor);
		execve(plan.path, plan.arguments, plan.environment);
	}

	const int err = errno;
	const ssize_t n = write(plan.failure, &err, sizeof(err));

	(void)n;
	_exit(127);
}

bool child::start(const start_plan &plan)
{
	sigset_t all, before;

	/* The calling program's signal handlers must not run in the child. */
	sigfillset(&all);
	pthread_sigmask(SIG_SETMASK, &all, &before);
	pid_ = fork();
	if (pid_ == 0)
		become(plan);

	const int err = errno;

	pthread_sigmask(SIG_SETMASK, &before, nullptr);
	/* Here as well, since either of the two may be the first to run. */
	if (pid_ > 0)
		setpgid(pid_, pid_);
	errno = err;
	return pid_ > 0;
}

bool child::ended(void)
{
	siginfo_t info = {};

	if (ended_ || pid_ < 0)
		return true;
	/* Left waiting, it keeps its ID and that of its group taken. */
	if (waitid(P_PID, static_cast<id_t>(pid_), &info,
		   WEXITED | WNOHANG | WNOWAIT) != 0) {
		if (errno == EINTR)
			return false;
		lost_ = true;
		ended_ = true;
	} else {
		ended_ = info.si_pid == pid_;
	}
	return ended_;
}

int child::finish(void)
{
	const pid_t pid = pid_;
	int status = 0;
	pid_t got;

	pid_ = -1;
	if (lost_)
		return -1;
	kill(-pid, SIGKILL);
	do {
		got = waitpid(pid, &status, 0);
	} while (got < 0 && errno == EINTR);
	if (got != pid)
		return -1;
	return WIFSIGNALED(status) ? 128 + WTERMSIG(status) :
		WEXITSTATUS(status);
}

/* Asks first: a program may have files to put away. */
void child::stop(void)
{
	if (pid_ < 0)
		return;
	if (!ended()) {
		const steady::time_point until = steady::now() + grace_;

		kill(-pid_, SIGTERM);
		while (!ended() && steady::now() < until)
			poll(nullptr, 0, 10);
	}
	finish();
}

static const std::string *find_variable(const std::vector<std::string> &all,
					const std::string &name)
{
	for (const std::string &v : all) {
		if (v.compare(0, name.size() + 1, name + "=") == 0)
			return &v;
	}
	return nullptr;
}

/* An empty part of PATH means the current directory, and is left out. */
static bool find_program(const process_request &req, std::string *out)
{
	const std::string *path = find_variable(req.environment, "PATH");
	std::string all = path ? path->substr(5) :
		"/usr/local/bin:/usr/bin:/bin";

	if (req.program.find('/') != std::string::npos) {
		*out = req.program;
		return true;
	}
	all += ':';
	for (std::size_t at = 0, end; (end = all.find(':', at)) !=
	     std::string::npos; at = end + 1) {
		const std::string file = all.substr(at, end - at) + "/" +
			req.program;
		struct stat st;

		if (end > at && stat(file.c_str(), &st) == 0 &&
		    S_ISREG(st.st_mode) && access(file.c_str(), X_OK) == 0) {
			*out = file;
			return true;
		}
	}
	return false;
}

static std::vector<char *> pointers_to(std::vector<std::string> *strings)
{
	std::vector<char *> out;

	for (std::string &s : *strings)
		out.push_back(s.data());
	out.push_back(nullptr);
	return out;
}

static bool has_null_byte(const std::vector<std::string> &strings)
{
	return std::any_of(strings.begin(), strings.end(),
			   [](const std::string &s) {
		return s.find('\0') != std::string::npos;
	});
}

/* Reads what is there. False when there will be no more. */
static bool read_some(const descriptor &from, std::string *out)
{
	char buffer[16384];
	const ssize_t n = read(from.get(), buffer, sizeof(buffer));

	if (n < 0 && (errno == EINTR || errno == EAGAIN))
		return true;
	if (n <= 0)
		return false;
	out->append(buffer, static_cast<std::size_t>(n));
	return true;
}

/* Passes on the lines that are whole, from "*at" on. */
static void pass_lines(const process_request &req, std::string *errors,
		       std::size_t *at, bool all)
{
	for (std::size_t end; *at < errors->size(); *at = end) {
		const std::size_t line = errors->find('\n', *at);

		if (line == std::string::npos && !all)
			break;
		end = line == std::string::npos ? errors->size() : line + 1;
		if (req.on_error_line)
			req.on_error_line(errors->substr(
				*at, std::min(line, errors->size()) - *at));
	}
	if (errors->size() > 2 * kMaxErrors) {
		const std::size_t cut = std::min(errors->size() - kMaxErrors,
						 *at);

		errors->erase(0, cut);
		*at -= cut;
		/* A line without an end is no line. */
		if (errors->size() > 2 * kMaxErrors) {
			errors->clear();
			*at = 0;
		}
	}
}

static error follow(const process_request &req, child *c, pipe_ends *output,
		    pipe_ends *errors, process_result *out)
{
	const steady::time_point start = steady::now();
	steady::time_point next_watch = start + kWatchInterval;
	steady::time_point drain_until = steady::time_point::max();
	bool output_open = true, errors_open = true;
	std::size_t passed = 0;

	while (output_open || errors_open || !c->ended()) {
		/* A descriptor of -1 is left out. */
		pollfd fds[2] = {
			{ output_open ? output->read.get() : -1, POLLIN, 0 },
			{ errors_open ? errors->read.get() : -1, POLLIN, 0 },
		};
		const bool reading = output_open || errors_open;

		if (poll(fds, 2, reading ? 50 : 5) > 0) {
			if (fds[0].revents)
				output_open = read_some(output->read,
							&out->output);
			if (fds[1].revents)
				errors_open = read_some(errors->read,
							&out->errors);
			pass_lines(req, &out->errors, &passed, false);
		}
		if (out->output.size() > req.max_output)
			return error(errc::too_large, req.program +
				     " writes more than " +
				     std::to_string(req.max_output) +
				     " bytes");

		const steady::time_point now = steady::now();

		if (reading && c->ended()) {
			if (drain_until == steady::time_point::max())
				drain_until = now + kDrainTime;
			if (now >= drain_until)
				break;
		}
		if (req.timeout.count() > 0 && now - start >= req.timeout)
			return error(errc::timed_out, req.program +
				     " was not done after " +
				     std::to_string(req.timeout.count()) +
				     " ms");
		if (req.watch && now >= next_watch) {
			if (error e = req.watch())
				return e;
			next_watch = now + kWatchInterval;
		}
	}
	pass_lines(req, &out->errors, &passed, true);
	return error();
}

static error cannot_start(const process_request &req, errc code, int err)
{
	return error(code, "cannot run " + req.program + ": " +
		     std::strerror(err));
}

error run_process(const process_request &req, process_result *out)
{
	std::vector<std::string> arguments = req.arguments;
	std::vector<std::string> environment = req.environment;
	pipe_ends output, errors, failure;
	descriptor input;
	std::string path;
	int err = 0;

	*out = process_result();
	arguments.insert(arguments.begin(), req.program);
	if (req.program.empty() || has_null_byte(arguments) ||
	    has_null_byte(environment))
		return error(errc::invalid_argument, "a program without a "
			     "name, or a null byte in what it is given");
	if (!find_program(req, &path))
		return cannot_start(req, errc::program_missing, ENOENT);
	if (!input.set(open("/dev/null", O_RDONLY | O_CLOEXEC)) ||
	    !make_pipe(&output) || !make_pipe(&errors) || !make_pipe(&failure))
		return cannot_start(req, errc::program_failed, errno);

	const std::vector<char *> argv = pointers_to(&arguments);
	const std::vector<char *> envp = pointers_to(&environment);
	const long most = sysconf(_SC_OPEN_MAX);
	child c(req.grace);

	if (!c.start({ path.c_str(), argv.data(), envp.data(), input.get(),
		       output.write.get(), errors.write.get(),
		       failure.write.get(),
		       static_cast<int>(std::min(most < 0 ? 1024 : most,
						 65536L)), getpid() }))
		return cannot_start(req, errc::program_failed, errno);
	output.write.reset();
	errors.write.reset();
	failure.write.reset();

	/* It ends without a word when the process has become the program. */
	ssize_t n;

	do {
		n = read(failure.read.get(), &err, sizeof(err));
	} while (n < 0 && errno == EINTR);
	if (n == static_cast<ssize_t>(sizeof(err)))
		return cannot_start(req, errc::program_missing, err);

	if (error e = follow(req, &c, &output, &errors, out))
		return e;
	out->status = c.finish();
	return error();
}

} /* namespace libsocial */
