#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

# MrDocs and Doxygen read the tagfiles each other writes. The tests need
# Doxygen 1.15 or newer, the oldest version they were run with, so they are
# registered only when `find_package(Doxygen)` finds it, and a machine without
# it skips them without a message. Doxygen 1.9.8 does not copy the names a
# using-declaration brings in.
find_package(Doxygen 1.15 QUIET)
if (NOT DOXYGEN_FOUND)
    return()
endif ()

# The arguments of the in-tree tool, joined so that they pass through a
# command line as one value
set(MRDOCS_DOXYGEN_TEST_ARGS ${MRDOCS_BUILTIN_DIR_ARGS})
list(JOIN MRDOCS_DOXYGEN_TEST_ARGS "|" MRDOCS_DOXYGEN_TEST_ARGS)

# MrDocs writes the tagfile of a library and Doxygen documents a consumer
# that refers to it
add_test(NAME mrdocs-doxygen-reads-mrdocs-tagfile
    COMMAND ${CMAKE_COMMAND}
        "-DMRDOCS=$<TARGET_FILE:mrdocs>"
        "-DMRDOCS_ARGS=${MRDOCS_DOXYGEN_TEST_ARGS}"
        "-DDOXYGEN=${DOXYGEN_EXECUTABLE}"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/mrdocs-to-doxygen"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckMrdocsToDoxygen.cmake")

# Doxygen writes the tagfile of a library and MrDocs documents a consumer
# that refers to it
add_test(NAME mrdocs-reads-doxygen-tagfile
    COMMAND ${CMAKE_COMMAND}
        "-DMRDOCS=$<TARGET_FILE:mrdocs>"
        "-DMRDOCS_ARGS=${MRDOCS_DOXYGEN_TEST_ARGS}"
        "-DDOXYGEN=${DOXYGEN_EXECUTABLE}"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/doxygen-to-mrdocs"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckDoxygenToMrdocs.cmake")

set_tests_properties(
    mrdocs-doxygen-reads-mrdocs-tagfile
    mrdocs-reads-doxygen-tagfile
    PROPERTIES LABELS integration)
