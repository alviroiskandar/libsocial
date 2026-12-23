#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
"""Check man/ against the C API's headers.

Every function has a page or an alias to one, whose NAME and SYNOPSIS
name it with the same parameters; every page belongs to a function or is
the overview; every error code is in libsocial_strerror(3); and groff has
nothing to complain about. Prints every problem and exits with 1 if there
is any. Run from the root of the repository.
"""

import pathlib
import re
import subprocess
import sys

MAN = pathlib.Path("man")
HEADERS = ["include/libsocial/libsocial.h", "include/libsocial/version.h.in"]
OVERVIEWS = {"libsocial", "libsocial_post"}

problems = []


def problem(where, what):
    problems.append(f"check-man: {where}: {what}")


def plain(prototype):
    return re.sub(r"\s+", "", prototype)


def main():
    source = "".join(pathlib.Path(h).read_text() for h in HEADERS)
    functions = {
        re.search(r"(\w+)\(", p).group(1): plain(p)
        for p in re.findall(r"^LIBSOCIAL_API ([^;]+;)", source, re.MULTILINE)}
    pages = {p.stem: p.read_text() for p in sorted(MAN.glob("*.3"))}

    for name, prototype in functions.items():
        page = pages.get(name, "")
        alias = re.fullmatch(r"\.so man3/(\w+)\.3\n", page)
        target = alias.group(1) if alias else name
        text = pages.get(target, "")
        if not text:
            problem(f"{MAN}/{name}.3", "is missing, or its target is")
            continue
        names = re.search(r"^\.SH NAME\n(.*?) \\- ", text, re.MULTILINE)
        if not names or name not in names.group(1).split(", "):
            problem(f"{MAN}/{target}.3", f"NAME does not list {name}")
        synopsis = re.search(r"^\.SH SYNOPSIS\n(.*?)^\.SH ", text,
                             re.MULTILINE | re.DOTALL).group(1)
        shown = "".join(re.sub(r'^\.\w+ |"', "", line)
                        for line in synopsis.splitlines())
        if prototype not in plain(shown):
            problem(f"{MAN}/{target}.3", f"SYNOPSIS lacks {prototype}")
    for name in pages:
        if name not in functions and name not in OVERVIEWS:
            problem(f"{MAN}/{name}.3", "belongs to no function")

    for code in re.findall(r"^\t(LIBSOCIAL_ERR_\w+)", source, re.MULTILINE):
        if f".B {code}\n" not in pages.get("libsocial_strerror", ""):
            problem(f"{MAN}/libsocial_strerror.3", f"lacks {code}")

    for name, text in pages.items():
        if text.startswith(".so"):
            continue
        said = subprocess.run(["groff", "-man", "-Tutf8", "-ww", "-z",
                               str(MAN / f"{name}.3")],
                              capture_output=True, text=True).stderr
        for line in said.splitlines():
            problem(f"{MAN}/{name}.3", line)

    print("\n".join(problems), end="\n" if problems else "")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
