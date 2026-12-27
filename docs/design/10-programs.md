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
