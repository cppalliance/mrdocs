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

"""Require one guard block in every section of the invariant pages.

A page under docs/modules/ROOT/pages/contribute/invariants/ has one `==`
section per rule, and each section ends with a `.Guard` block that names the
tool that checks the rule. A rule that no tool checks says so in its guard:

    .Guard
    [NOTE]
    ====
    No tool checks this rule.
    ====

The check fails on a section with no guard, with more than one, with a guard
that has no text, or with text after its guard. It cannot tell whether a guard is true. Lines inside
code, literal, comment and passthrough blocks are not read, so a `==` title in
a code sample is not a section. It prints one line per section, exits 1 when
any section is found, and prints nothing and exits 0 otherwise. With `--sarif
FILE` it also writes the sections as a SARIF file, under the rule
`invariant-guard` of the documentation invariants page.

By default it checks every section of the pages the branch changed since the
merge base of HEAD with the base ref (see `changed_lines.py`), because a
removed guard leaves no changed line behind. `--base REF` picks another base
and `--all` checks every page. The root is the repository that holds this
script, so the working directory does not matter:

    python3 -I utils/lint/check_invariant_guards.py
    python3 -I utils/lint/check_invariant_guards.py --base HEAD~3
    python3 -I utils/lint/check_invariant_guards.py --all
"""

import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import changed_lines
import sarif
from check_section_titles import prose_lines

RULE = "invariant-guard"

PAGES_DIR = Path("docs/modules/ROOT/pages/contribute/invariants")

ROOT = Path(__file__).resolve().parents[2]

SECTION = re.compile(r"^==\s+(\S.*?)\s*$")

HEADING = re.compile(r"^=+\s+\S")


def guard_has_text(lines):
    """Return whether the block that starts at `lines`, right after its
    `.Guard` title, has text. The block ends at the next heading, because
    nothing below the heading belongs to the guard. It is delimited by `====`
    or `--`, or it is a paragraph."""
    position = 0
    while position < len(lines) and lines[position].startswith("["):
        position += 1
    if position == len(lines) or HEADING.match(lines[position]):
        return False
    first = lines[position]
    if first == "--" or (len(first) >= 4 and set(first) == {"="}):
        for line in lines[position + 1:]:
            if line == first or HEADING.match(line):
                return False
            if line and not line.startswith("["):
                return True
        return False
    return bool(first)


def guard_is_last(lines):
    """Return whether the section ends with the block that starts at `lines`,
    right after its `.Guard` title. An attribute line such as `[#id]` right
    above the next section belongs to that section."""
    end = next((i for i, line in enumerate(lines) if SECTION.match(line)), len(lines))
    position = 0
    while position < end and lines[position].startswith("["):
        position += 1
    first = lines[position] if position < end else ""
    if first == "--" or (len(first) >= 4 and set(first) == {"="}):
        closing = first
        position += 1
    else:
        closing = ""
    while position < end and lines[position] != closing:
        position += 1
    after = [line for line in lines[position + 1:end] if line]
    if end < len(lines):
        while after and after[-1].startswith("["):
            after.pop()
    return not after


def find_sections(text):
    """Return a [line number, title, guards] list per `==` section of `text`,
    where `guards` holds, for each `.Guard` block, whether it has text and
    whether it ends the section."""
    lines = list(prose_lines(text))
    sections = []
    for index, (number, line) in enumerate(lines):
        match = SECTION.match(line)
        if match:
            sections.append([number, match.group(1), []])
        elif line == ".Guard" and sections:
            following = [after for _, after in lines[index + 1:]]
            sections[-1][2].append((guard_has_text(following), guard_is_last(following)))
    return sections


def find_problems(root, change=None):
    """Return a (path, line, message) triple per section under `root` without
    exactly one guard with text at its end, the path relative to `root`. `change` limits
    the pages to those it touched."""
    problems = []
    touched = None if change is None else set(change.files())
    for path in sorted((root / PAGES_DIR).rglob("*.adoc")):
        rel = path.relative_to(root).as_posix()
        if touched is not None and rel not in touched:
            continue
        for number, title, guards in find_sections(path.read_text(encoding="utf-8", errors="replace")):
            if not guards:
                reason = "has no .Guard block"
            elif len(guards) > 1:
                reason = "has %d .Guard blocks, and a section takes one" % len(guards)
            elif not guards[0][0]:
                reason = "has a .Guard block with no text"
            elif not guards[0][1]:
                problems.append((
                    rel,
                    number,
                    f'{rel}:{number}: "{title}" has text after its .Guard block; '
                    'move the block to the end of the section',
                ))
                continue
            else:
                continue
            problems.append((
                rel,
                number,
                f'{rel}:{number}: "{title}" {reason}; name the tool that checks '
                'the rule, or write "No tool checks this rule."',
            ))
    return problems


def check(root, change=None):
    """Return one message per section under `root` that breaks the rule."""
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
        print("check_invariant_guards: %s; use --base REF or --all" % error)
        return 1
    problems = find_problems(ROOT, change)
    for _, _, line in problems:
        print(line)
    if args.sarif:
        log = sarif.Log("check_invariant_guards", [RULE])
        for rel, number, line in problems:
            log.add(RULE, line, uri=rel, start_line=number)
        log.write(args.sarif)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
