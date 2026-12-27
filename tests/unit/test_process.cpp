// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/process.hpp>

#include <gtest/gtest.h>

#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <fstream>
#include <stdexcept>
#include <thread>

using namespace libsocial;
using clock_type = std::chrono::steady_clock;
using std::chrono::milliseconds;

static const std::string kPath = "PATH=/usr/local/bin:/usr/bin:/bin";

/* Whether a process runs. One that nobody has waited for yet does not. */
static bool is_running(const std::string &pid)
{
	std::ifstream in("/proc/" + pid + "/stat");
	std::string stat;

	if (!std::getline(in, stat))
		return false;
	return stat.compare(stat.rfind(')'), 4, ") Z ") != 0;
}

static bool ends_soon(const std::string &pid)
{
	for (int i = 0; i < 100 && is_running(pid); i++)
		std::this_thread::sleep_for(milliseconds(10));
	return !is_running(pid);
}

namespace {

class process_test : public testing::Test {
protected:
	error run(const std::string &script)
	{
		req.program = "sh";
		req.arguments = { "-c", script };
		return run_process(req, &got);
	}

	void SetUp(void) override { req.environment = { kPath }; }

	process_request	req;
	process_result	got;
};

/* Sets what a signal does, for as long as it lives. */
class signal_setting {
public:
	signal_setting(int s, void (*handler)(int)) :
		signal_(s), before_(signal(s, handler))
	{
	}

	~signal_setting(void) { signal(signal_, before_); }

private:
	const int	signal_;
	void		(*const before_)(int);
};

} /* namespace */

TEST_F(process_test, returns_what_the_program_says)
{
	std::vector<std::string> lines;

	req.on_error_line = [&](const std::string &line) {
		lines.push_back(line);
	};
	EXPECT_FALSE(run("echo out; echo one >&2; printf two >&2; exit 3"));
	EXPECT_EQ(got.status, 3);
	EXPECT_EQ(got.output, "out\n");
	EXPECT_EQ(got.errors, "one\ntwo");
	EXPECT_EQ(lines, (std::vector<std::string>{ "one", "two" }));

	EXPECT_FALSE(run("kill -KILL $$"));
	EXPECT_EQ(got.status, 128 + SIGKILL);
	EXPECT_EQ(got.output, "");
}

TEST_F(process_test, passes_arguments_and_environment_as_they_are)
{
	req.program = "sh";
	req.arguments = { "-c", "printf '<%s>' \"$@\"; printf '%s' \"$A\"",
			  "sh", "a b", "", "$(id)", "'\"\n*", "--" };
	req.environment = { kPath, "A=1 = $HOME" };
	EXPECT_FALSE(run_process(req, &got));
	EXPECT_EQ(got.output, "<a b><><$(id)><'\"\n*><-->1 = $HOME");

	/* What the calling program has is not passed on by itself. */
	setenv("LIBSOCIAL_TEST_SECRET", "x", 1);
	EXPECT_FALSE(run("printf '%s' \"$LIBSOCIAL_TEST_SECRET\""));
	EXPECT_EQ(got.output, "");
	unsetenv("LIBSOCIAL_TEST_SECRET");
}

TEST_F(process_test, says_when_there_is_no_program)
{
	req.program = "libsocial-no-such-program";
	EXPECT_EQ(run_process(req, &got).code(), errc::program_missing);
	req.program = "/nowhere/program";
	EXPECT_EQ(run_process(req, &got).code(), errc::program_missing);
	/* A directory and a file that is no program. */
	req.program = "/";
	EXPECT_EQ(run_process(req, &got).code(), errc::program_missing);
	req.program = "/etc/passwd";
	EXPECT_EQ(run_process(req, &got).code(), errc::program_missing);

	req.program = "";
	EXPECT_EQ(run_process(req, &got).code(), errc::invalid_argument);
	req.program = "sh";
	req.arguments = { std::string("a\0b", 3) };
	EXPECT_EQ(run_process(req, &got).code(), errc::invalid_argument);

	/* It is the PATH of the program that counts. */
	req.arguments = { "-c", "exit 0" };
	req.environment = { "PATH=/nowhere:" };
	EXPECT_EQ(run_process(req, &got).code(), errc::program_missing);
}

TEST_F(process_test, gives_the_program_nothing_to_read)
{
	EXPECT_FALSE(run("cat; echo done"));
	EXPECT_EQ(got.output, "done\n");
}

TEST_F(process_test, takes_much_from_both_outputs)
{
	EXPECT_FALSE(run("i=0; while [ $i -lt 4000 ]; do i=$((i + 1)); "
			 "printf '%0100d\\n' $i; printf '%0100d\\n' $i >&2; "
			 "done"));
	EXPECT_EQ(got.output.size(), 404000u);
	/* Of the errors, the end is what tells. */
	EXPECT_LT(got.errors.size(), 200000u);
	EXPECT_EQ(got.errors.substr(got.errors.size() - 5), "4000\n");

	req.max_output = 1000;
	EXPECT_EQ(run("while :; do echo much; done").code(), errc::too_large);
}

TEST_F(process_test, ends_what_takes_too_long_with_all_it_started)
{
	const clock_type::time_point start = clock_type::now();

	req.timeout = milliseconds(300);
	EXPECT_EQ(run("sleep 60 & echo $!; wait").code(), errc::timed_out);
	EXPECT_LT(clock_type::now() - start, milliseconds(3000));
	ASSERT_GT(got.output.size(), 1u);
	got.output.pop_back();
	EXPECT_TRUE(ends_soon(got.output));

	/* One that does not want to end does so nevertheless. */
	req.grace = milliseconds(100);
	EXPECT_EQ(run("trap '' TERM; echo $$; while :; do sleep 0.05; done")
		  .code(), errc::timed_out);
	got.output.pop_back();
	EXPECT_TRUE(ends_soon(got.output));
}

TEST_F(process_test, lets_a_program_put_its_files_away)
{
	char name[] = "/tmp/libsocial-process-XXXXXX";
	const int fd = mkstemp(name);

	ASSERT_GE(fd, 0);
	close(fd);
	req.timeout = milliseconds(300);
	EXPECT_EQ(run(std::string("trap 'rm ") + name + "; exit' TERM; "
		      "while :; do sleep 0.05; done").code(), errc::timed_out);
	EXPECT_NE(access(name, F_OK), 0);
	unlink(name);
}

TEST_F(process_test, does_not_wait_for_what_is_left_behind)
{
	const clock_type::time_point start = clock_type::now();

	/* The background process holds the output open. */
	EXPECT_FALSE(run("sleep 60 & echo $!"));
	EXPECT_EQ(got.status, 0);
	EXPECT_LT(clock_type::now() - start, milliseconds(3000));
	got.output.pop_back();
	EXPECT_TRUE(ends_soon(got.output));

	/* And this one closes its outputs long before it ends. */
	EXPECT_FALSE(run("exec >&- 2>&-; sleep 0.3; exit 4"));
	EXPECT_EQ(got.status, 4);
}

TEST_F(process_test, asks_whether_to_go_on)
{
	int asked = 0;

	req.watch = [&]() {
		return ++asked < 2 ? error() :
			error(errc::too_large, "enough");
	};
	EXPECT_EQ(run("sleep 60").code(), errc::too_large);
	EXPECT_EQ(asked, 2);

	/* An exception of the caller's leaves no process behind either. */
	std::string pid;

	req.watch = nullptr;
	req.on_error_line = [&](const std::string &line) {
		pid = line;
		throw std::runtime_error("no more");
	};
	EXPECT_THROW(run("echo $$ >&2; exec sleep 60"), std::runtime_error);
	EXPECT_TRUE(ends_soon(pid));
}

TEST_F(process_test, passes_on_no_files_and_no_signal_settings)
{
	const int fd = open("/dev/null", O_WRONLY);

	ASSERT_GE(fd, 0);
	ASSERT_EQ(dup2(fd, 9), 9);
	EXPECT_FALSE(run("(echo x >&9) 2>/dev/null && echo open || "
			 "echo closed"));
	EXPECT_EQ(got.output, "closed\n");
	close(9);
	close(fd);

	const signal_setting ignored(SIGPIPE, SIG_IGN);
	sigset_t some, before;

	sigemptyset(&some);
	sigaddset(&some, SIGTERM);
	pthread_sigmask(SIG_BLOCK, &some, &before);
	EXPECT_FALSE(run("kill -PIPE $$; echo alive"));
	EXPECT_EQ(got.status, 128 + SIGPIPE);
	EXPECT_FALSE(run("kill -TERM $$; echo alive"));
	EXPECT_EQ(got.status, 128 + SIGTERM);
	pthread_sigmask(SIG_SETMASK, &before, nullptr);
}

TEST_F(process_test, works_in_a_program_that_ignores_its_children)
{
	const signal_setting ignored(SIGCHLD, SIG_IGN);

	EXPECT_FALSE(run("echo out; exit 3"));
	EXPECT_EQ(got.output, "out\n");
	EXPECT_EQ(got.status, -1) << "nobody can know it";
}

TEST_F(process_test, works_in_a_program_without_standard_files)
{
	const int in = dup(0), out = dup(1), err = dup(2);
	error e;

	close(0);
	close(1);
	close(2);
	e = run("cat; echo out; echo err >&2");
	dup2(in, 0);
	dup2(out, 1);
	dup2(err, 2);
	close(in);
	close(out);
	close(err);
	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(got.output, "out\n");
	EXPECT_EQ(got.errors, "err\n");
}
