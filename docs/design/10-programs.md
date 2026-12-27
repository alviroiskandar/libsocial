# 10. Other programs

Some platforms change faster than a library can follow. For those,
libsocial can run a program that is made for them, when the program that
uses the library allows it.

### Running a program

`util/process.cpp` makes a process and runs the program in it, and returns
when it has ended:

- **No shell.** The arguments reach the program as they are, whatever is in
  them.
- **Nothing inherited by accident.** The program gets the environment it is
  given, an empty input, and pipes for its outputs. Files that the calling
  program has open are closed, and signals that it ignores or blocks work
  as usual.
- **Nothing left behind.** The program runs in a process group of its own.
  When it takes too long, writes too much or the call is broken off, the
  group is asked to end (`SIGTERM`), so that it can put its files away, and
  ended three seconds later (`SIGKILL`). What a program that has ended left
  running in the group is ended as well. On Linux, the program is also
  asked to end when the calling program dies.
- **Safe with threads.** Between `fork()` and `execve()` only functions are
  called that are safe in a signal handler: another thread may have held a
  lock when the process was made.

A program that ignores `SIGCHLD` never learns how its children end. The
status is unknown then, so nothing may depend on it alone.

### yt-dlp

[yt-dlp](https://github.com/yt-dlp/yt-dlp) knows how to get videos from
many sites, and is changed within days when one of them is. Why it is used,
and why as a program, is in the
[decision](decisions/2026-12-28-yt-dlp.md).

**It is optional twice.** `LIBSOCIAL_YTDLP` leaves it out of the build:
then nothing in the library can start a program, and the functions are there
but fail with `program_missing`. In a build that has it,
`client_options::ytdlp` has to enable it: a library must not start programs
that nobody expects.

**The program that uses the library decides everything**: which yt-dlp, its
arguments, its environment, its files. `ytdlp/ytdlp.cpp` puts the command
line together in this order, and with yt-dlp the last one wins:

1. `--ignore-config`, unless configuration files are wanted. They are
   written for a person's own use, and could change what is printed or where
   files go.
2. The options that have a field of their own. The proxy is not among them:
   it goes into the environment, since every user of the machine can read the
   arguments of a program, and it may hold a password.
3. What a module prefers, such as the format.
4. `ytdlp_options::arguments`.
5. What a module relies on, such as `--dump-single-json`, and after `--`
   the link, which the module has made itself from a checked ID.

**Errors** come as text. A table of words turns them into the codes of
section 3, Errors; what it does not know is `program_failed`. The words are
yt-dlp's and the platform's, so the table is a guess that can be out of
date, but the message always has yt-dlp's own words.

**What the library cannot promise** for a request that yt-dlp makes: it
does not go through `http_client`, its hosts are not checked, its headers
are yt-dlp's, and the limits hold only as far as the library can see them
from outside: the time, and the size of files as they grow.
