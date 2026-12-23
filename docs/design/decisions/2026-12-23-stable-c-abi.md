# Decision log: 2026-12-23, the C API is the stable ABI

The library is written in C++ and offers both languages, but promises a
stable binary interface only in C.

- Classes with standard library types in a shared library's interface
  tie a program to the compiler and the standard library it was built
  with, and adding a field to `post` breaks every program built before.
  Hiding all fields behind accessors would keep the layout, and lose
  what makes the C++ API pleasant: `post` is a value to copy, move and
  look into.
- The C API has opaque pointers and accessors anyway, which costs
  nothing there and lets the C++ side change.

Programs in C++ are rebuilt with each new `SONAME`, which is usual;
programs in C, and other languages through C, are not. The C API wraps
the C++ one and never the other way round, so that there is one
implementation.
