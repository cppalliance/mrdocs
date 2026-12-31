#!/usr/bin/env python3
#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

"""Require the long code examples of the user pages to come from files.

Code written in a page is never compiled or run, so it breaks without a
warning. A C++, JavaScript or Lua block of a docs/modules/ROOT/pages/**/*.adoc
page therefore has at most MAX_LINES lines of its own. A longer one goes in an
example or a fixture that a test runs, and the page includes it:

    [source,lua]
    ----
    include::example$examples/extensions/ghostwriter/addons/extensions/ghostwriter.lua[]
    ----

`include::` lines do not count. The pages under `contribute/` are left alone,
because their samples of wrong code are not meant to compile. A block inside
another code, literal, comment or passthrough block is a sample of AsciiDoc,
not an example. The check prints one line per block, exits 1 when any block is
too long, and prints nothing and exits 0 otherwise. With `--sarif FILE` it also
writes the blocks as a SARIF file, under the rule `doc-examples` of the
documentation invariants page.

By default it checks only the blocks with a line the branch changed since the
merge base of HEAD with the base ref (see `changed_lines.py`); `--base REF`
picks another base and `--all` checks every block. The root is the repository
that holds this script, so the working directory does not matter:

    python3 -I utils/lint/check_doc_examples.py
    python3 -I utils/lint/check_doc_examples.py --base HEAD~3
    python3 -I utils/lint/check_doc_examples.py --all
"""

import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import changed_lines
import sarif

RULE = "doc-examples"

MAX_LINES = 5

PAGES_DIR = Path("docs/modules/ROOT/pages")

CONTRIBUTE_DIR = PAGES_DIR / "contribute"

ROOT = Path(__file__).resolve().parents[2]

LANGUAGES = {"cpp": "C++", "c++": "C++", "javascript": "JavaScript", "js": "JavaScript", "lua": "Lua"}

SOURCE = re.compile(r"^\[(?:source[^,\]]*|),\s*([^,\]\s]+)")

FENCE_CHARS = ({"-"}, {"."}, {"/"}, {"+"})


def find_blocks(text):
    """Return a (start line, fence line, last line, language, length) tuple
    per C++, JavaScript or Lua block of `text`. The block starts at its first
    attribute or title line and ends at its closing fence, and the fence line
    is the one a finding reports. The length leaves out the `include::` lines."""
    blocks = []
    fence = None
    language = None
    start = 1
    first = length = 0
    for number, line in enumerate(changed_lines.split_lines(text), 1):
        stripped = line.rstrip()
        if fence is not None:
            if stripped != fence:
                length += not stripped.startswith("include::")
                continue
            if language in LANGUAGES and set(fence) <= {"-", "."}:
                blocks.append((start, first, number, LANGUAGES[language], length))
            fence = language = None
            start = number + 1
        elif len(stripped) >= 4 and set(stripped) in FENCE_CHARS:
            fence, first, length = stripped, number, 0
        elif SOURCE.match(stripped):
            language = SOURCE.match(stripped).group(1).lower()
        elif not re.match(r"^(\.[^\s.]|\[)", stripped):
            language = None
            start = number + 1
    return blocks


def find_problems(root, change=None):
    """Return a (path, line, message) triple per block under `root` that is too
    long, the path relative to `root`. `change` limits the blocks to those it
    touched."""
    problems = []
    touched_files = None if change is None else set(change.files())
    for path in sorted((root / PAGES_DIR).rglob("*.adoc")):
        if (root / CONTRIBUTE_DIR) in path.parents:
            continue
        rel = path.relative_to(root).as_posix()
        if touched_files is not None and rel not in touched_files:
            continue
        touched = None if change is None else change.lines(rel)
        for start, first, last, language, length in find_blocks(path.read_text(encoding="utf-8", errors="replace")):
            if length <= MAX_LINES:
                continue
            if touched is not None and touched.isdisjoint(range(start, last + 1)):
                continue
            problems.append((
                rel,
                first,
                f"{rel}:{first}: {language} block of {length} lines, the cap is {MAX_LINES}; "
                "move the code to a file that a test runs, and include it",
            ))
    return problems


def check(root, change=None):
    """Return one message per block under `root` that is too long."""
    return [message for _, _, message in find_problems(root, change)]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--sarif", metavar="FILE",
                        help="also write the findings to FILE as SARIF")
    changed_lines.add_arguments(parser)
    args = parser.parse_args(argv)
    try:
        change = changed_lines.from_args(args, ROOT)
    except changed_lines.NoBase as error:
        print("check_doc_examples: %s; use --base REF or --all" % error)
        return 1
    problems = find_problems(ROOT, change)
    for _, _, line in problems:
        print(line)
    if args.sarif:
        log = sarif.Log("check_doc_examples", [RULE])
        for rel, number, line in problems:
            log.add(RULE, line, uri=rel, start_line=number)
        log.write(args.sarif)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
