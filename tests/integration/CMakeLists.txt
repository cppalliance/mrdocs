#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

# The suites in this directory use the built tool from outside, as a user does,
# and every test of them carries the `integration` label:
#   ctest --test-dir <build> -L integration
#
# cmake/ is a separate project that CI configures against an install
# prefix, so no add_subdirectory reaches it.
add_subdirectory(doxygen)
add_subdirectory(plugin-api)

# `--help` marks the options that are deprecated.
add_test(NAME help-marks-deprecated-options
         COMMAND $<TARGET_FILE:mrdocs> --help)
set_tests_properties(help-marks-deprecated-options PROPERTIES
    LABELS integration
    PASS_REGULAR_EXPRESSION "--report=<value>[ ]+The minimum reporting level \\(deprecated\\)")

# With `inline-namespace-members: move`, the warning about a specialization
# has its template arguments.
add_test(NAME warning-names-specialization
         COMMAND $<TARGET_FILE:mrdocs>
             "--config=${CMAKE_CURRENT_SOURCE_DIR}/warnings/mrdocs.yml"
             "--output=${CMAKE_CURRENT_BINARY_DIR}/warnings"
             ${MRDOCS_BUILTIN_DIR_ARGS})
set_tests_properties(warning-names-specialization PROPERTIES
    LABELS integration
    PASS_REGULAR_EXPRESSION "'lib::v2::box<char>' is not documented: it conflicts with 'lib::box'")
