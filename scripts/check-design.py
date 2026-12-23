#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
"""Check the files of the design against their index (docs/design.md).

- The sections are named and headed by their number, and listed in the
  index, whose table names every subsection.
- The decisions are named and headed by their date.
- Relative links in the documentation lead to files.
- "design.md section N, Name" in a tracked file, and "section N, Name"
  within the design, name a section and a subsection that exist.

Prints every problem and exits with 1 if there is any. Run from the root
of the repository.
"""

import pathlib
import re
import subprocess
import sys

DOCS = pathlib.Path("docs")
INDEX = DOCS / "design.md"
DESIGN = DOCS / "design"
DECISIONS = DESIGN / "decisions"

problems = []


def problem(where, what):
    problems.append(f"check-design: {where}: {what}")


def read_sections():
    """{number: (title, [subsections], path)} of the section files."""
    sections = {}
    for path in sorted(DESIGN.glob("*.md")):
        text = path.read_text()
        name = re.fullmatch(r"(\d\d)-[a-z0-9]+(?:-[a-z0-9]+)*", path.stem)
        title = re.match(r"# (\d+)\. (.+)\n", text)
        if not name:
            problem(path, "is not named NN-name.md")
        elif not title or int(title.group(1)) != int(name.group(1)):
            problem(path, f"does not start with '# {int(name.group(1))}. "
                          "<title>'")
        else:
            subsections = re.findall(r"^### (.+)$", text, re.MULTILINE)
            sections[int(title.group(1))] = (title.group(2), subsections,
                                             path)
    return sections


def check_index(sections):
    text = INDEX.read_text()
    listed = re.findall(r"^- \[(\d+)\. (.+?)\]\((.+?)\): \S", text,
                        re.MULTILINE)
    want = [(str(n), title, str(path.relative_to(DOCS)))
            for n, (title, _, path) in sections.items()]
    for entry in want:
        if entry not in listed:
            problem(INDEX, "does not list '{}. {}' as {}".format(*entry))
    for entry in listed:
        if entry not in want:
            problem(INDEX, "lists '{}. {}' as {}, which is not "
                           "there".format(*entry))

    table = re.findall(r"^\| (\d+) \| (.+?) \| \[(.+?)\]\((.+?)\) \|$", text,
                       re.MULTILINE)
    want = [(str(n), name, str(path.relative_to(DOCS)))
            for n, (title, subsections, path) in sections.items()
            for name in [title, *subsections]]
    have = [(n, name, target) for n, name, label, target in table
            if label == target]
    if have != want or len(have) != len(table):
        for entry in want:
            if entry not in have:
                problem(INDEX, "the table lacks section {}, {}, in "
                               "{}".format(*entry))
        for entry in have:
            if entry not in want:
                problem(INDEX, "the table has section {}, {}, which is not "
                               "in {}".format(*entry))
        if sorted(have) == sorted(want):
            problem(INDEX, "the table is not in the order of the sections")
        if len(have) != len(table):
            problem(INDEX, "a link of the table does not show its target")


def check_decisions():
    for path in sorted(DECISIONS.glob("*")):
        name = re.fullmatch(r"(\d{4}-\d\d-\d\d)-[a-z0-9]+(?:-[a-z0-9]+)*\.md",
                            path.name)
        if not name:
            problem(path, "is not named YYYY-MM-DD-name.md")
        elif not path.read_text().startswith(
                f"# Decision log: {name.group(1)}, "):
            problem(path, "does not start with '# Decision log: "
                          f"{name.group(1)}, <title>'")


def check_links():
    pages = sorted(DOCS.rglob("*.md"))
    readme = pathlib.Path("README.md")
    if readme.is_file():
        pages.append(readme)
    for path in pages:
        for number, line in enumerate(path.read_text().splitlines(), 1):
            if line.startswith("    "):
                continue
            for target in re.findall(r"\]\(([^)\s]+)\)", line):
                if re.match(r"[a-z]+:|#", target):
                    continue
                if not (path.parent / target.split("#")[0]).exists():
                    problem(f"{path}:{number}", f"links to {target}, which "
                                                "is missing")


def check_references(sections):
    """References wrap over lines, also in comments, whose leaders go."""
    files = subprocess.run(["git", "ls-files", "-z", "--cached", "--others",
                            "--exclude-standard"], check=True,
                           capture_output=True, text=True).stdout
    leader = re.compile(r"^[ \t]*(?://+|#+|\*+|\.\\\"|<!--)?[ \t]*",
                        re.MULTILINE)
    for name in filter(None, files.split("\0")):
        path = pathlib.Path(name)
        try:
            text = path.read_text()
        except (UnicodeDecodeError, FileNotFoundError, IsADirectoryError):
            continue
        inside = path.parent in (DESIGN, DECISIONS)
        text = leader.sub("", text)
        prefix = r"(?:design\.md\s+)?" if inside else r"design\.md\s+"
        for found in re.finditer(prefix + r"\bsection\s+(\d+)"
                                 r"(?:,\s+([A-Z][^.;:)]*))?", text):
            where = f"{path}:{text.count(chr(10), 0, found.start()) + 1}"
            number = int(found.group(1))
            if number not in sections:
                problem(where, f"design.md has no section {number}")
                continue
            title, subsections, _ = sections[number]
            named = " ".join((found.group(2) or "").split())
            if named and not any(named.startswith(known)
                                 for known in [title, *subsections]):
                problem(where, f"design.md section {number} has no "
                               f"'{named}'")


def main():
    sections = read_sections()
    check_index(sections)
    check_decisions()
    check_links()
    check_references(sections)
    print("\n".join(problems), end="\n" if problems else "")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
