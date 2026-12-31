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

"""Tests for utils/lint/check_doc_examples.py, run on scratch trees."""

import contextlib
import io
import json
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import changed_lines
import check_doc_examples
from tests import gitrepo

PAGES = "docs/modules/ROOT/pages/"


def block(language, lines, fence="----"):
    """Return a source block of `language` with `lines` lines of code."""
    return "[source,%s]\n%s\n%s%s\n" % (language, fence, "code;\n" * lines, fence)


class DocExampleTests(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)

    def _check(self, text, name="extensions/a.adoc"):
        gitrepo.write(self.tmp, PAGES + name, "= Page\n\n" + text)
        return check_doc_examples.check(self.tmp)

    def test_a_long_block_is_flagged_at_its_fence(self):
        (problem,) = self._check(block("javascript", 6))
        self.assertEqual(
            problem,
            PAGES + "extensions/a.adoc:4: JavaScript block of 6 lines, the cap is 5; "
            "move the code to a file that a test runs, and include it")

    def test_a_block_at_the_cap_passes(self):
        self.assertEqual(self._check(block("lua", 5)), [])

    def test_every_language_and_spelling_counts(self):
        for language in ("cpp", "c++", "javascript", "js", "lua", "Lua", 'cpp,subs="verbatim"', " cpp"):
            with self.subTest(language):
                self.assertEqual(len(self._check(block(language, 6))), 1)
        for line in ("[,cpp]", "[source%linenums,cpp]"):
            with self.subTest(line):
                self.assertEqual(len(self._check(line + "\n----\n" + "code;\n" * 6 + "----\n")), 1)

    def test_other_languages_pass(self):
        for language in ("yaml", "bash", "text", "cmake"):
            with self.subTest(language):
                self.assertEqual(self._check(block(language, 20)), [])
        self.assertEqual(self._check("----\n" + "code;\n" * 9 + "----\n"), [])

    def test_another_attribute_line_keeps_the_language(self):
        self.assertEqual(len(self._check(
            '[source,cpp]\n[subs="verbatim,macros"]\n----\n' + "code;\n" * 6 + "----\n")), 1)

    def test_a_title_can_sit_between_the_language_and_the_fence(self):
        self.assertEqual(len(self._check("[source,cpp]\n.main.cpp\n----\n" + "code;\n" * 6 + "----\n")), 1)

    def test_the_language_does_not_reach_a_later_block(self):
        self.assertEqual(self._check("[source,cpp]\nint x;\n\n----\n" + "code;\n" * 9 + "----\n"), [])

    def test_included_lines_do_not_count(self):
        self.assertEqual(self._check(
            "[source,cpp]\n----\n" + "include::example$a.cpp[]\n" * 9 + "----\n"), [])

    def test_a_sample_inside_another_block_is_not_read(self):
        self.assertEqual(self._check("[source,asciidoc]\n------\n%s------\n" % block("cpp", 9)), [])
        self.assertEqual(self._check("////\n%s////\n" % block("cpp", 9)), [])

    def test_the_contributor_pages_are_left_alone(self):
        self.assertEqual(self._check(block("cpp", 9), "contribute/invariants/cpp.adoc"), [])

    def test_sarif_names_the_page_and_line(self):
        self.addCleanup(setattr, check_doc_examples, "ROOT", check_doc_examples.ROOT)
        check_doc_examples.ROOT = self.tmp
        self._check(block("cpp", 7))
        target = self.tmp / "out.sarif"
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(check_doc_examples.main(["--all", "--sarif", str(target)]), 1)
        run = json.loads(target.read_text(encoding="utf-8"))["runs"][0]
        self.assertEqual(run["tool"]["driver"]["rules"], [{
            "id": "doc-examples", "helpUri":
            "https://mrdocs.com/docs/mrdocs/develop/contribute/invariants/documentation.html#doc-examples"}])
        (result,) = run["results"]
        self.assertEqual(result["message"]["text"], out.getvalue().strip())
        physical = result["locations"][0]["physicalLocation"]
        self.assertEqual(physical["artifactLocation"]["uri"], PAGES + "extensions/a.adoc")
        self.assertEqual(physical["region"]["startLine"], 4)


class IncrementalDocExampleTests(unittest.TestCase):
    PAGE = PAGES + "a.adoc"

    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.repo = gitrepo.init(os.path.join(self.tmp, "repo"))
        gitrepo.write(self.repo, self.PAGE, "= Page\n\n" + block("cpp", 8))
        gitrepo.commit_base(self.repo)

    def _check(self):
        change = changed_lines.Change(self.repo, changed_lines.resolve_base(self.repo)[0])
        return [(rel, line) for rel, line, _ in check_doc_examples.find_problems(self.repo, change)]

    def test_an_old_block_passes_until_the_branch_edits_it(self):
        gitrepo.write(self.repo, self.PAGE, "= Page\n\n%s\nNew text.\n" % block("cpp", 8))
        self.assertEqual(self._check(), [])
        gitrepo.write(self.repo, self.PAGE, "= Page\n\n" + block("cpp", 9))
        self.assertEqual(self._check(), [(self.PAGE, 4)])

    def test_a_change_to_the_source_line_touches_the_block(self):
        page = "= Page\n\n[source,%s]\n----\n" + "code;\n" * 6 + "----\n"
        gitrepo.write(self.repo, self.PAGE, page % "text")
        gitrepo.commit_base(self.repo, "text block")
        gitrepo.write(self.repo, self.PAGE, page % "cpp")
        self.assertEqual(self._check(), [(self.PAGE, 4)])

    def test_a_new_block_is_flagged(self):
        gitrepo.write(self.repo, self.PAGE, "= Page\n\n%s\n%s" % (block("cpp", 8), block("lua", 6)))
        self.assertEqual(self._check(), [(self.PAGE, 16)])

    def test_main_takes_base_and_all(self):
        self.addCleanup(setattr, check_doc_examples, "ROOT", check_doc_examples.ROOT)
        check_doc_examples.ROOT = self.repo
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(check_doc_examples.main([]), 0)
            self.assertEqual(check_doc_examples.main(["--base", "HEAD"]), 0)
            self.assertEqual(check_doc_examples.main(["--all"]), 1)
            gitrepo.git(self.repo, "update-ref", "-d", "refs/remotes/upstream/develop")
            self.assertEqual(check_doc_examples.main([]), 1)
        self.assertIn("no base found, tried", out.getvalue())


if __name__ == "__main__":
    unittest.main()
