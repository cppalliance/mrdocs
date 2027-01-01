#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs

cmake_minimum_required(VERSION 3.13)

# Doxygen documents the library and writes its tagfile, and MrDocs documents
# the consumer with that tagfile. MrDocs must resolve every reference of the
# consumer, and each one must link to the page of Doxygen that documents it.
#
#   cmake -D MRDOCS=<mrdocs> -D "MRDOCS_ARGS=<arguments joined with |>"
#         -D DOXYGEN=<doxygen> -D SOURCE_DIR=<this directory>
#         -D WORK_DIR=<scratch directory> -P CheckDoxygenToMrdocs.cmake

include("${CMAKE_CURRENT_LIST_DIR}/CheckLinks.cmake")

string(REPLACE "|" ";" MRDOCS_ARGS "${MRDOCS_ARGS}")
set(LIBRARY_DIR "${SOURCE_DIR}/library")
set(CONSUMER_DIR "${SOURCE_DIR}/consumer")
set(OUTPUT_DIR "${WORK_DIR}/library")
set(CONSUMER_OUTPUT "${WORK_DIR}/consumer")
set(TAGFILE "${OUTPUT_DIR}/lib.tag")
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}" "${OUTPUT_DIR}")

configure_file("${LIBRARY_DIR}/Doxyfile.in" "${WORK_DIR}/Doxyfile" @ONLY)
run_tool("doxygen" "${DOXYGEN}" "${WORK_DIR}/Doxyfile")
if (NOT EXISTS "${TAGFILE}")
    message(FATAL_ERROR "doxygen did not write ${TAGFILE}")
endif ()

configure_file("${CONSUMER_DIR}/mrdocs.yml.in" "${WORK_DIR}/mrdocs.yml" @ONLY)
run_tool("mrdocs" "${MRDOCS}"
    "--config=${WORK_DIR}/mrdocs.yml"
    "--output=${CONSUMER_OUTPUT}"
    ${MRDOCS_ARGS}
    "${CONSUMER_DIR}/consumer.cpp")
if ("${tool_output}" MATCHES "Failed to resolve reference to '([^']*)'")
    message(FATAL_ERROR
        "mrdocs could not resolve '${CMAKE_MATCH_1}':\n${tool_output}")
endif ()

page_links("${CONSUMER_OUTPUT}/app/consume.html" links)

# Doxygen names a page after the symbol, and a member is an anchor on the page
# of its class or namespace. The page names are matched by the name of the
# symbol they hold, so that the keyword Doxygen puts in front of it (`class`
# or `struct`), the inline namespace in its path, and the anchor it makes up
# are the ones of any version. A `|` cannot be in a pattern, as it separates
# the reference from the pattern.
set(anchor "#a?[0-9a-zA-Z_]+")
set(kind "[a-z]+")
set(inline_v2 "(v2_1_1)?")
set(expected
    "lib::widget|${kind}lib_1_1widget\\.html"
    "lib::widget::nested|${kind}lib_1_1widget_1_1nested\\.html"
    "lib::widget::h(int)|${kind}lib_1_1widget\\.html${anchor}"
    "lib::widget::value|${kind}lib_1_1widget\\.html${anchor}"
    "lib::widget::widget(int)|${kind}lib_1_1widget\\.html${anchor}"
    "lib::f(int)|namespacelib\\.html${anchor}"
    "lib::f(double)|namespacelib\\.html${anchor}"
    "lib::box|${kind}lib_1_1box\\.html"
    "lib::box< int >|${kind}lib_1_1box_3_01int_01_4\\.html"
    "lib::box< T * >|${kind}lib_1_1box_3_01_t_01_5_01_4\\.html"
    "lib::box< int >::get_int|${kind}lib_1_1box_3_01int_01_4\\.html${anchor}"
    "lib::widget::shade|${kind}lib_1_1widget\\.html${anchor}"
    "lib::widget::color|${kind}lib_1_1widget\\.html${anchor}"
    "lib::widget::red|${kind}lib_1_1widget\\.html${anchor}"
    "lib::widget_alias|namespacelib\\.html${anchor}"
    "lib::handle|namespacelib\\.html${anchor}"
    "lib::box_alias|namespacelib\\.html${anchor}"
    "lib::widget::size_type|${kind}lib_1_1widget\\.html${anchor}"
    "lib::var|namespacelib\\.html${anchor}"
    "lib::os|${kind}lib_1_1os\\.html"
    "lib::os::run|${kind}lib_1_1os\\.html${anchor}"
    "lib::ofree(int)|namespacelib\\.html${anchor}"
    "lib::gadget|${kind}lib_1_1${inline_v2}gadget\\.html"
    "lib::gadget::run|${kind}lib_1_1${inline_v2}gadget\\.html${anchor}")
set(distinct
    "lib::f(int),lib::f(double)"
    "lib::box,lib::box< int >,lib::box< T * >")
check_links("${links}" "${expected}" "${distinct}")
