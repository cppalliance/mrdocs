#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

# How a malformed cond or endcond marker is reported. The script runs mrdocs on
# a tree of this directory and checks the output; see cond-markers/check.cmake
# for the meaning of each argument.
list(JOIN MRDOCS_BUILTIN_DIR_ARGS "|" MRDOCS_BUILTIN_DIR_ARGS_JOINED)
function (mrdocs_add_cond_markers_test name tree expect)
    cmake_parse_arguments(PARSE_ARGV 3 ARG "" "WARNINGS;FILES" "ARGS")
    list(JOIN ARG_ARGS "|" extra_args)
    add_test(NAME ${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DMRDOCS=$<TARGET_FILE:mrdocs>"
            "-DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/${tree}/mrdocs.yml"
            "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/${name}"
            "-DEXTRA_ARGS=${MRDOCS_BUILTIN_DIR_ARGS_JOINED}|${extra_args}"
            "-DEXPECT=${expect}"
            "-DWARNINGS=${ARG_WARNINGS}"
            "-DFILES=${ARG_FILES}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cond-markers/check.cmake"
        )
endfunction ()

set(MRDOCS_COND_MARKER_WARNINGS
    "include/unmatched.hpp:3:=unmatched|include/stray.hpp:7:=stray")
set(MRDOCS_COND_OUTSIDE_WARNINGS "outside/outside.hpp:7:=stray")

# Each marker is reported once, however many translation units include its file.
mrdocs_add_cond_markers_test(mrdocs-warn-cond-markers cond-markers once
    WARNINGS "${MRDOCS_COND_MARKER_WARNINGS}")

# The warnings are errors under warn-as-error, so the run fails.
mrdocs_add_cond_markers_test(mrdocs-warn-cond-markers-as-error cond-markers failure
    WARNINGS "${MRDOCS_COND_MARKER_WARNINGS}"
    ARGS --warn-as-error=true)

# No warning is printed when warnings are off.
mrdocs_add_cond_markers_test(mrdocs-warn-cond-markers-off cond-markers silent
    FILES "unmatched.hpp|stray.hpp"
    ARGS --warnings=false)

# A marker in a system header, or in a file that is not an input, is not
# reported as a warning, so warn-as-error does not fail.
mrdocs_add_cond_markers_test(mrdocs-warn-cond-markers-skipped cond-markers-skipped silent
    FILES "system.hpp|outside.hpp"
    ARGS --warn-as-error=true)

# A marker in a file that is not an input is still found, and reported at the
# debug level, and a marker in a system header is never reported, not even
# there.
mrdocs_add_cond_markers_test(mrdocs-warn-cond-markers-skipped-debug cond-markers-skipped seen
    WARNINGS "${MRDOCS_COND_OUTSIDE_WARNINGS}"
    FILES "system.hpp"
    ARGS --log-level=debug)

# Every test of this directory belongs to the integration category.
get_property(mrdocs_diagnostics_tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${mrdocs_diagnostics_tests} PROPERTIES LABELS integration)
