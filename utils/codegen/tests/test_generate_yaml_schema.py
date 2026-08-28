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

"""Tests for utils/codegen/generate-yaml-schema.py, run on the options of the repository."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CODEGEN = Path(__file__).resolve().parent.parent
SCRIPT = CODEGEN / "generate-yaml-schema.py"


def generate():
    """Return the properties of the schema the script writes."""
    with tempfile.TemporaryDirectory() as out:
        path = Path(out) / "mrdocs.schema.json"
        subprocess.run(
            [sys.executable, str(SCRIPT), "--output", str(path)],
            check=True, stdout=subprocess.DEVNULL)
        return json.loads(path.read_text(encoding="utf-8"))["properties"]


class DeprecatedOptionTests(unittest.TestCase):
    def test_deprecated_options_are_marked(self):
        properties = generate()
        marked = {
            name for name, value in properties.items()
            if value.get("deprecated")}
        self.assertIn("tagfile", marked)
        self.assertIn("extract-friends", marked)
        self.assertNotIn("output-tagfile", marked)


if __name__ == "__main__":
    unittest.main()
