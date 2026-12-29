#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

# Each variant has to log the warnings that warnings.txt holds, as the page
# includes it.
mrdocs_add_extension_example(project-conventions MODE report
    INPUT "${CMAKE_CURRENT_SOURCE_DIR}"
    FILTER ": low-quality brief: " SORT
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/warnings.txt")

# The example with its own mrdocs.yml, which commits no reference.
mrdocs_add_example(DIRECTORY . CONFIG mrdocs.yml RUN_ONLY)

# report.py captures the warnings of that run as warnings.txt, and its update
# target rewrites the file.
mrdocs_add_example(DIRECTORY . NAME extensions-project-conventions-report
    SCRIPT report.py OUTPUTS warnings.txt)
