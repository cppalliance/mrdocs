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

"""Tests for utils/lint/check_invariant_guards.py, run on scratch trees."""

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
import check_invariant_guards
from tests import gitrepo

PAGES = "docs/modules/ROOT/pages/contribute/invariants/"
GUARD = ".Guard\n[NOTE]\n====\nNo tool checks this rule.\n====\n"


class InvariantGuardTests(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)

    def _check(self, text, name=PAGES + "cpp.adoc"):
        gitrepo.write(self.tmp, name, text)
        return check_invariant_guards.check(self.tmp)

    def test_a_section_without_a_guard_is_flagged(self):
        (problem,) = self._check("= C++\n\n== Data members first\n\nText.\n")
        self.assertEqual(
            problem,
            PAGES + 'cpp.adoc:3: "Data members first" has no .Guard block; name the '
            'tool that checks the rule, or write "No tool checks this rule."')

    def test_a_section_with_a_guard_passes(self):
        self.assertEqual(self._check("= C++\n\n== One\n\nText.\n\n%s\n== Two\n\n%s" % (GUARD, GUARD)), [])

    def test_the_guard_of_another_section_does_not_count(self):
        (problem,) = self._check("= C++\n\n== One\n\n%s\n== Two\n\nText.\n" % GUARD)
        self.assertIn('cpp.adoc:11: "Two" has no .Guard block', problem)

    def test_two_guards_are_flagged(self):
        (problem,) = self._check("= C++\n\n== One\n\n%s\n%s" % (GUARD, GUARD))
        self.assertIn('"One" has 2 .Guard blocks', problem)

    def test_a_guard_without_text_is_flagged(self):
        for guard in (".Guard\n[NOTE]\n====\n====\n", ".Guard\n[NOTE]\n====\n\n====\n", ".Guard\n[NOTE]\n",
                      ".Guard\n", ".Guard\n[NOTE]\n====\n"):
            with self.subTest(guard):
                (problem,) = self._check("= C++\n\n== One\n\n" + guard)
                self.assertIn('"One" has a .Guard block with no text', problem)

    def test_a_guard_ends_at_the_next_section(self):
        (problem,) = self._check(
            "= C++\n\n== Rule 1\n\n.Guard\n[NOTE]\n== Rule 2\n\n.Guard\nNOTE: Ok.\n")
        self.assertIn('"Rule 1" has a .Guard block with no text', problem)

    def test_a_guard_cut_short_by_a_section_is_flagged(self):
        (problem,) = self._check(
            "= C++\n\n== Rule 1\n\n.Guard\n[NOTE]\n====\n\n== Rule 2\n\n.Guard\nNOTE: Ok.\n")
        self.assertIn('"Rule 1" has a .Guard block with no text', problem)

    def test_the_heading_after_an_empty_guard_is_not_its_text(self):
        for after in ("[#two]\n== Two\n\n.Guard\nNOTE: Ok.\n", "=== Detail\nText.\n", "[#detail]\n=== Detail\nText.\n"):
            for guard in (".Guard\n[NOTE]\n", ".Guard\n[NOTE]\n====\n\n"):
                with self.subTest(after=after, guard=guard):
                    (problem,) = self._check("= C++\n\n== One\n\n" + guard + after)
                    self.assertIn('"One" has a .Guard block with no text', problem)

    def test_an_empty_open_block_guard_is_flagged(self):
        (problem,) = self._check("= C++\n\n== Rule 1\n\n.Guard\n--\n--\n")
        self.assertIn('"Rule 1" has a .Guard block with no text', problem)

    def test_a_guard_can_be_a_paragraph(self):
        self.assertEqual(self._check("= C++\n\n== One\n\n.Guard\nNOTE: No tool checks this rule.\n"), [])

    def test_text_after_the_guard_is_flagged(self):
        paragraph = ".Guard\nNOTE: No tool checks this rule.\n"
        open_block = ".Guard\n--\nNo tool checks this rule.\n--\n"
        for guard in (GUARD, paragraph, open_block):
            for after in ("\nMore.\n", "\nMore.\n\n[#two]\n== Two\n\n" + GUARD, "\n=== Detail\n", "\n* Item\n"):
                with self.subTest(guard=guard, after=after):
                    self.assertEqual(self._check("= C++\n\n== One\n\n" + guard + after), [
                        PAGES + 'cpp.adoc:3: "One" has text after its .Guard block; '
                        'move the block to the end of the section'])

    def test_the_id_of_the_next_section_is_not_text_after_the_guard(self):
        self.assertEqual(self._check(
            "= C++\n\n== One\n\n%s\n[#two]\n== Two\n\n%s" % (GUARD, GUARD)), [])

    def test_a_subsection_belongs_to_its_section(self):
        self.assertEqual(self._check("= C++\n\n== One\n\n=== Detail\n\nText.\n\n" + GUARD), [])

    def test_titles_and_guards_inside_code_are_not_read(self):
        self.assertEqual(self._check("= Docs\n\n== One\n\n----\n== Sample\n----\n\n" + GUARD), [])
        (problem,) = self._check("= Docs\n\n== One\n\n----\n%s----\n" % GUARD)
        self.assertIn('"One" has no .Guard block', problem)

    def test_only_the_invariant_pages_count(self):
        self.assertEqual(self._check("= Page\n\n== One\n", "docs/modules/ROOT/pages/contribute/docs.adoc"), [])

    def test_sarif_names_the_page_and_line(self):
        self.addCleanup(setattr, check_invariant_guards, "ROOT", check_invariant_guards.ROOT)
        check_invariant_guards.ROOT = self.tmp
        self._check("= C++\n\n== One\n\nText.\n")
        target = self.tmp / "out.sarif"
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(check_invariant_guards.main(["--all", "--sarif", str(target)]), 1)
        run = json.loads(target.read_text(encoding="utf-8"))["runs"][0]
        self.assertEqual(run["tool"]["driver"]["rules"], [{
            "id": "invariant-guard", "helpUri":
            "https://mrdocs.com/docs/mrdocs/develop/contribute/invariants/documentation.html#invariant-guard"}])
        (result,) = run["results"]
        self.assertEqual(result["message"]["text"], out.getvalue().strip())
        physical = result["locations"][0]["physicalLocation"]
        self.assertEqual(physical["artifactLocation"]["uri"], PAGES + "cpp.adoc")
        self.assertEqual(physical["region"]["startLine"], 3)


class IncrementalInvariantGuardTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.repo = gitrepo.init(os.path.join(self.tmp, "repo"))
        gitrepo.write(self.repo, PAGES + "old.adoc", "= Old\n\n== Without a guard\n")
        gitrepo.write(self.repo, PAGES + "cpp.adoc", "= C++\n\n== One\n\n" + GUARD)
        gitrepo.commit_base(self.repo)

    def _check(self):
        change = changed_lines.Change(self.repo, changed_lines.resolve_base(self.repo)[0])
        return [(rel, line) for rel, line, _ in check_invariant_guards.find_problems(self.repo, change)]

    def test_an_untouched_page_passes(self):
        self.assertEqual(self._check(), [])
        self.assertEqual(len(check_invariant_guards.check(self.repo)), 1)

    def test_a_removed_guard_is_flagged(self):
        gitrepo.write(self.repo, PAGES + "cpp.adoc", "= C++\n\n== One\n")
        self.assertEqual(self._check(), [(PAGES + "cpp.adoc", 3)])

    def test_a_new_section_without_a_guard_is_flagged(self):
        gitrepo.write(self.repo, PAGES + "cpp.adoc", "= C++\n\n== One\n\n%s\n== Two\n" % GUARD)
        self.assertEqual(self._check(), [(PAGES + "cpp.adoc", 11)])

    def test_main_takes_base_and_all(self):
        self.addCleanup(setattr, check_invariant_guards, "ROOT", check_invariant_guards.ROOT)
        check_invariant_guards.ROOT = self.repo
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(check_invariant_guards.main([]), 0)
            self.assertEqual(check_invariant_guards.main(["--base", "HEAD"]), 0)
            self.assertEqual(check_invariant_guards.main(["--all"]), 1)
            gitrepo.git(self.repo, "update-ref", "-d", "refs/remotes/upstream/develop")
            self.assertEqual(check_invariant_guards.main([]), 1)
        self.assertIn("no base found, tried", out.getvalue())


if __name__ == "__main__":
    unittest.main()
