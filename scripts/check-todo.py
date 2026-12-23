#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
"""Check docs/TODO.md against docs/todo/ (docs/TODO.md, Checking the list).

Prints every problem and exits with 1 if there is any. Run from the root
of the repository.
"""

import pathlib
import re
import sys

TODO = pathlib.Path("docs/TODO.md")
ITEMS = pathlib.Path("docs/todo")
ROW = re.compile(r"^- \[`([a-z0-9]+(?:-[a-z0-9]+)*)`\]"
                 r"\(todo/([^)]+)\.md\): (\S.*)$")
SECTIONS = ["Why", "Scope", "Depends on", "Done when"]

problems = []


def problem(where, what):
    problems.append(f"check-todo: {where}: {what}")


def read_rows():
    """The slugs of the rows, in their order."""
    slugs = []
    for number, line in enumerate(TODO.read_text().splitlines(), 1):
        if not line.startswith("- ["):
            continue
        where = f"{TODO}:{number}"
        row = ROW.match(line)
        if not row:
            problem(where, "not a row as the rules describe it")
            continue
        slug, link, _ = row.groups()
        if slug != link:
            problem(where, f"the row of {slug} links to todo/{link}.md")
        if slug in slugs:
            problem(where, f"{slug} has two rows")
        slugs.append(slug)
    return slugs


def section(text, title):
    """The text under a "## title" heading, or None without one."""
    found = re.search(rf"^## {re.escape(title)}\n(.*?)(?=^## |\Z)", text,
                      re.MULTILINE | re.DOTALL)
    return found.group(1).strip() if found else None


def check_item(path, slugs):
    slug = path.stem
    text = path.read_text()
    if slug not in slugs:
        problem(path, f"has no row in {TODO}")
        return
    if text.split("\n", 1)[0] != f"# {slug}":
        problem(path, f"does not start with '# {slug}'")
    for title in SECTIONS:
        if not section(text, title):
            problem(path, f"has no text under '## {title}'")
    for needed in re.findall(r"^- `?([a-z0-9-]+)`?",
                             section(text, "Depends on") or "",
                             re.MULTILINE):
        if needed not in slugs:
            problem(path, f"depends on {needed}, which has no row")
        elif slugs.index(needed) >= slugs.index(slug):
            problem(path, f"depends on {needed}, which is listed after it")


def check_ascii():
    for path in [pathlib.Path("README.md"), *pathlib.Path("docs").rglob("*")]:
        if not path.is_file():
            continue
        for number, line in enumerate(path.read_bytes().splitlines(), 1):
            if not line.isascii():
                problem(f"{path}:{number}", "not plain ASCII")


def main():
    slugs = read_rows()
    for slug in slugs:
        if not (ITEMS / f"{slug}.md").is_file():
            problem(TODO, f"links to {ITEMS}/{slug}.md, which is missing")
    for path in sorted(ITEMS.glob("*")):
        check_item(path, slugs)
    check_ascii()
    print("\n".join(problems), end="\n" if problems else "")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
