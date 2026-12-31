#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs

cmake_minimum_required(VERSION 3.13)

# MrDocs documents the library and writes its tagfile, and Doxygen documents
# the consumer with that tagfile. Doxygen must read the tagfile without a
# warning, and each reference of the consumer must link to the page of MrDocs
# that documents it.
#
#   cmake -D MRDOCS=<mrdocs> -D "MRDOCS_ARGS=<arguments joined with |>"
#         -D DOXYGEN=<doxygen> -D SOURCE_DIR=<this directory>
#         -D WORK_DIR=<scratch directory> -P CheckMrdocsToDoxygen.cmake

include("${CMAKE_CURRENT_LIST_DIR}/CheckLinks.cmake")

string(REPLACE "|" ";" MRDOCS_ARGS "${MRDOCS_ARGS}")
set(LIBRARY_DIR "${SOURCE_DIR}/library")
set(CONSUMER_DIR "${SOURCE_DIR}/consumer")
set(LIBRARY_OUTPUT "${WORK_DIR}/library")
set(OUTPUT_DIR "${WORK_DIR}/consumer")
set(TAGFILE "${LIBRARY_OUTPUT}/lib.tag.xml")
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}" "${OUTPUT_DIR}")

# MrDocs writes the tagfile next to the pages
run_tool("mrdocs" "${MRDOCS}"
    "--config=${LIBRARY_DIR}/mrdocs.yml"
    "--output=${LIBRARY_OUTPUT}"
    ${MRDOCS_ARGS}
    "${LIBRARY_DIR}/lib.cpp")
if (NOT EXISTS "${TAGFILE}")
    message(FATAL_ERROR "mrdocs did not write ${TAGFILE}")
endif ()

configure_file("${CONSUMER_DIR}/Doxyfile.in" "${WORK_DIR}/Doxyfile" @ONLY)
run_tool("doxygen" "${DOXYGEN}" "${WORK_DIR}/Doxyfile")

# A warning is a tagfile Doxygen could not read, or a reference it could not
# resolve
file(READ "${OUTPUT_DIR}/warnings.txt" warnings)
if (NOT "${warnings}" STREQUAL "")
    message(FATAL_ERROR "doxygen warned:\n${warnings}")
endif ()

page_links("${OUTPUT_DIR}/html/namespaceapp.html" links)

set(expected
    "lib::widget|lib/widget\\.html"
    "lib::widget::nested|lib/widget/nested\\.html"
    "lib::widget::h(int)|lib/widget/h-[0-9a-f]+\\.html"
    "lib::widget::value|lib/widget/value\\.html"
    "lib::widget::widget(int)|lib/widget/2constructor-[0-9a-f]+\\.html"
    "lib::f(int)|lib/f-[0-9a-f]+\\.html"
    "lib::f(double)|lib/f-[0-9a-f]+\\.html"
    "lib::box|lib/box-[0-9a-f]+\\.html"
    "lib::box< int >|lib/box-[0-9a-f]+\\.html"
    "lib::box< T * >|lib/box-[0-9a-f]+\\.html"
    "lib::box< int >::get_int|lib/box-[0-9a-f]+/get_int\\.html"
    "lib::widget::shade|lib/widget/shade\\.html"
    "lib::widget::color|lib/widget/color\\.html"
    "lib::widget::red|lib/widget/color\\.html"
    "lib::widget_alias|lib/widget_alias\\.html"
    "lib::handle|lib/handle\\.html"
    "lib::box_alias|lib/box_alias\\.html"
    "lib::widget::size_type|lib/widget/size_type\\.html"
    "lib::var|lib/var\\.html"
    "lib::os|other/os\\.html"
    "lib::os::run|other/os/run\\.html"
    "lib::ofree(int)|other/ofree-[0-9a-f]+\\.html"
    "lib::gadget|lib/gadget\\.html"
    "lib::gadget::run|lib/gadget/run\\.html")
set(distinct
    "lib::f(int),lib::f(double)"
    "lib::box,lib::box< int >,lib::box< T * >")
check_links("${links}" "${expected}" "${distinct}")
