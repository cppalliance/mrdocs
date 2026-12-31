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

"""Tests for utils/codegen/generate-config-info.py, run on the options of the repository."""

import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CODEGEN = Path(__file__).resolve().parent.parent
SCRIPT = CODEGEN / "generate-config-info.py"
OPTIONS = CODEGEN.parent.parent / "src" / "mrdocs" / "ConfigOptions.json"


def generate(hash_seed):
    """Return the files the script writes when Python hashes strings with `hash_seed`."""
    with tempfile.TemporaryDirectory() as out:
        subprocess.run(
            [sys.executable, str(SCRIPT), str(OPTIONS), out],
            env={**os.environ, "PYTHONHASHSEED": str(hash_seed)},
            check=True, stdout=subprocess.DEVNULL)
        return {
            path.relative_to(out).as_posix(): path.read_text(encoding="utf-8")
            for path in Path(out).rglob("*") if path.is_file()}


class ReproducibleOutputTests(unittest.TestCase):
    # MrDocs documents these headers, so an enumeration whose order changes
    # from one run to another changes the documentation of each run
    def test_output_does_not_depend_on_the_hash_seed(self):
        first = generate(1)
        self.assertIn("include/mrdocs/ConfigSchema.hpp", first)
        for hash_seed in (2, 3, 4):
            self.assertEqual(generate(hash_seed), first)


if __name__ == "__main__":
    unittest.main()
