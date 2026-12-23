#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
"""Check commit messages: scripts/check-commits.py <revision range>.

- The subject is "<area>: <Subject>", at most 72 columns, followed by an
  empty line.
- The body is wrapped at 72 columns. URLs, indented text (code, logs) and
  trailers may be longer.
- Punctuation is plain ASCII: no typographic quotes, dashes, arrows or
  emoji. Letters of any script are fine.
- One Signed-off-by, the author's.
- "Fixes:" has the form: Fixes: <12 hex digits> ("<subject>").
- No line that credits a tool.

Merges are left out. Prints every problem and exits with 1 if there is
any.
"""

import re
import subprocess
import sys
import unicodedata

WIDTH = 72
TYPOGRAPHIC = re.compile("[\x00-\x08\x0b-\x1f\x7f-\xa0\u200b-\u206f"
                         "\u2010-\u2027\u2190-\u21ff\u2600-\u27bf\ufe0f\ufeff"
                         "\U0001f000-\U0001faff]")
TRAILER = re.compile(r"^[A-Z][A-Za-z-]+: \S")
CREDIT = re.compile(r"^(co-authored-by|claude-session):|generated with",
                    re.IGNORECASE)


def git(*args):
    run = subprocess.run(["git", *args], capture_output=True, text=True)
    if run.returncode:
        sys.exit(f"check-commits: git {args[0]}: {run.stderr.strip()}")
    return run.stdout


def columns(line):
    """Wide characters, as in Japanese and Chinese, take two columns."""
    return sum(0 if unicodedata.combining(c) else
               2 if unicodedata.east_asian_width(c) in "WF" else 1
               for c in line)


def check(message, author):
    lines = message.rstrip("\n").split("\n")
    if columns(lines[0]) > WIDTH:
        yield f"the subject is longer than {WIDTH} columns"
    if not re.match(r"[a-z0-9][\w./+-]*(: [\w./+-]+)*: \S", lines[0]):
        yield "the subject is not '<area>: <Subject>'"
    if len(lines) > 1 and lines[1]:
        yield "the subject is not followed by an empty line"
    for line in lines[1:]:
        if (columns(line) > WIDTH and "://" not in line
                and not line.startswith((" ", "\t"))
                and not TRAILER.match(line)):
            yield f"longer than {WIDTH} columns: {line}"
    for line in lines:
        if TYPOGRAPHIC.search(line):
            yield f"typographic or invisible character: {line}"
        if CREDIT.search(line):
            yield f"credits a tool: {line}"
        if line.startswith("Fixes:") and not re.fullmatch(
                r'Fixes: [0-9a-f]{12} \(".+"\)', line):
            yield f"malformed Fixes tag: {line}"
    if lines.count(f"Signed-off-by: {author}") != 1:
        yield f"does not have one 'Signed-off-by: {author}'"


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.split("\n", 1)[0])
    failed = False
    for commit in git("rev-list", "--no-merges", sys.argv[1]).split():
        author = git("log", "-1", "--format=%an <%ae>", commit).strip()
        message = git("log", "-1", "--format=%B", commit)
        for what in check(message, author):
            print(f"check-commits: {commit[:12]}: {what}")
            failed = True
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
