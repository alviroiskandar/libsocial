#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
"""scripts/check-release.py [--message] vX.Y.Z

Checks that everything names the version that is to be released:
CMakeLists.txt, the manual pages, and the release's file in
docs/changelog/, whose text becomes the tag's message. When the tag is
there already, it has to be annotated, signed, and have that message.

--message prints the message for "git tag -F". Prints every problem and
exits with 1 if there is any. Run from the root of the repository.
"""

import pathlib
import re
import subprocess
import sys

problems = []


def problem(what):
    problems.append(f"check-release: {what}")


def git(*args):
    return subprocess.run(["git", *args], capture_output=True, text=True)


def read_notes(tag):
    path = pathlib.Path(f"docs/changelog/{tag}.md")
    if not path.is_file():
        problem(f"{path} is missing")
        return ""
    heading, _, body = path.read_text().partition("\n")
    if not re.fullmatch(rf"# {re.escape(tag)} \(\d{{4}}-\d\d-\d\d\)",
                        heading):
        problem(f"{path} does not start with '# {tag} (YYYY-MM-DD)'")
    body = body.strip("\n") + "\n"
    for line in body.splitlines():
        # git takes such lines for comments and drops them.
        if line.startswith("#"):
            problem(f"{path} has a line that starts with '#': {line}")
        if len(line) > 72 and "://" not in line and line[:1] != " ":
            problem(f"{path} has a line of more than 72 columns: {line}")
    return body


def check_files(tag):
    version = tag[1:]
    if not re.search(rf"^\tVERSION {re.escape(version)}$",
                     pathlib.Path("CMakeLists.txt").read_text(),
                     re.MULTILINE):
        problem(f"CMakeLists.txt does not have VERSION {version}")
    for page in pathlib.Path("man").glob("*.3"):
        text = page.read_text()
        if not text.startswith(".so") and f'"libsocial {version}"' not in text:
            problem(f"{page} does not say libsocial {version}")
    index = re.findall(r"^- \[(v[0-9.]+) \(",
                       pathlib.Path("docs/changelog.md").read_text(),
                       re.MULTILINE)
    if index[:1] != [tag]:
        problem(f"docs/changelog.md does not list {tag} first")
    for note in pathlib.Path("docs/changelog/unreleased").glob("*"):
        if note.name != "README.md":
            problem(f"{note} is to be taken into the release's text")


def check_tag(tag, message):
    if git("rev-parse", "-q", "--verify", f"refs/tags/{tag}").returncode:
        return
    if git("cat-file", "-t", tag).stdout.strip() != "tag":
        problem(f"the tag {tag} is not annotated")
        return
    if git("verify-tag", tag).returncode:
        problem(f"the tag {tag} has no good signature")
    content = git("cat-file", "tag", tag).stdout.partition("\n\n")[2]
    if content.partition("-----BEGIN ")[0] != message:
        problem(f"the message of the tag {tag} is not the release's text")


def main():
    args = sys.argv[1:]
    show = args[:1] == ["--message"]
    if len(args) != 1 + show or not re.fullmatch(
            r"v(0|[1-9]\d*)(\.(0|[1-9]\d*)){2}", args[-1]):
        sys.exit("usage: scripts/check-release.py [--message] vX.Y.Z")
    tag = args[-1]
    message = f"libsocial {tag}\n\n{read_notes(tag)}"
    check_files(tag)
    check_tag(tag, message)
    if problems:
        print("\n".join(problems), file=sys.stderr)
        return 1
    if show:
        print(message, end="")
    return 0


if __name__ == "__main__":
    sys.exit(main())
