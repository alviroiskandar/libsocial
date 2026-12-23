#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
"""scripts/check-symbols.py <libsocial.so>

Checks that the library exports the C API whole, and beside it nothing
but what the C++ headers declare. Weak symbols of the standard library's
templates are left out: every C++ library has them.
"""

import pathlib
import re
import subprocess
import sys


def main():
    headers = {p: p.read_text()
               for p in pathlib.Path("include/libsocial").iterdir()}
    c_api = set(re.findall(r"^LIBSOCIAL_API [^;(]*?(\w+)\(",
                           "".join(t for p, t in headers.items()
                                   if ".h" in p.suffixes), re.MULTILINE))
    cpp = "".join(t for p, t in headers.items() if p.suffix == ".hpp")
    exported = set()
    problems = []

    for line in subprocess.run(
            ["nm", "-D", "-C", "--defined-only", sys.argv[1]], check=True,
            capture_output=True, text=True).stdout.splitlines():
        kind, name = line.split(maxsplit=2)[1:]
        name = re.sub(r"^(vtable|typeinfo name|typeinfo) for ", "", name)
        if re.fullmatch(r"\w+", name):
            exported.add(name)
            if name not in c_api:
                problems.append(f"exports {name}")
        elif not name.startswith("libsocial::"):
            if kind not in "WVu":
                problems.append(f"exports {name}")
        else:
            # The mark is on the function itself or on its class.
            names = re.match(r"libsocial::(\w+)(?:::~?(\w+))?", name)
            if kind not in "WVu" and not any(
                    re.search(rf"LIBSOCIAL_API[^;{{]*\b{n}\b", cpp)
                    for n in names.groups() if n):
                problems.append(f"exports {name}")
    problems += [f"lacks {name}" for name in sorted(c_api - exported)]
    for p in problems:
        print(f"check-symbols: {sys.argv[1]} {p}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
