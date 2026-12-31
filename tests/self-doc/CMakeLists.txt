#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

set(MRDOCS_SELF_DOC_OUTPUT "${CMAKE_BINARY_DIR}/docs/self-reference")
# Self-documentation test: run mrdocs over its own build file with the noop
# generator (warn-as-error toggled by the strict flag). The addons check the
# project's own rules.
set(MRDOCS_SELF_DOC_ARGS
    "${CMAKE_SOURCE_DIR}/CMakeLists.txt"
    "--config=${CMAKE_SOURCE_DIR}/docs/mrdocs.yml"
    ${MRDOCS_BUILTIN_DIR_ARGS}
    "--addons-supplemental=${CMAKE_CURRENT_SOURCE_DIR}/addons"
    # The export-marker check reads the visibility attribute that MRDOCS_DECL
    # and its dom and handlebars twins expand to, so the run keeps
    # non-standard attributes.
    --non-standard-attributes=true
    --file-patterns=*.hpp
    # The check also reads the .ipp files, so a function declared in a header
    # and defined inline in an .ipp counts as defined in the headers.
    --file-patterns=*.ipp
    --generator=noop
    --log-level=debug
    $<$<BOOL:${MRDOCS_BUILD_STRICT_TESTS}>:--warn-as-error=true>)
add_test(NAME mrdocs-self-doc
    COMMAND mrdocs ${MRDOCS_SELF_DOC_ARGS} "--output=${MRDOCS_SELF_DOC_OUTPUT}")

# The export-marker check also needs the private members: one with its body in
# a source file is called by the inline functions of its class and needs the
# marker. This run extracts them, so the documentation warnings, which are
# enforced by the run above, are off. The check does nothing in a run that has
# no private members.
add_test(NAME mrdocs-self-doc-private
    COMMAND mrdocs ${MRDOCS_SELF_DOC_ARGS}
        "--output=${MRDOCS_SELF_DOC_OUTPUT}-private"
        --extract-private=true
        --warn-if-undocumented=false
        --warn-no-paramdoc=false
        --warn-unnamed-param=false
        --warn-if-undoc-enum-val=false)

# The checks that read the private members cover the headers under src/ too,
# which the runs above leave out: the data members of the classes declared
# there must still come first. Those headers need the include directories of
# the targets mrdocs-core depends on, which only this build knows, so this run
# names a reference translation unit and a compilation database that carries
# the directories. It names the inputs of the configuration again, plus src/,
# because an --input on the command line replaces the list the configuration
# gives. The documentation warnings are off, because the sources are not
# documented like the public API.
file(GLOB_RECURSE MRDOCS_SELF_DOC_REFERENCE_HEADERS CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/include/*.hpp"
    "${CMAKE_BINARY_DIR}/include/*.hpp"
    "${CMAKE_SOURCE_DIR}/libs/dom/include/*.hpp"
    "${CMAKE_SOURCE_DIR}/libs/handlebars/include/*.hpp"
    "${CMAKE_SOURCE_DIR}/libs/polyfill/include/*.hpp"
    "${CMAKE_SOURCE_DIR}/src/*.hpp")
set(MRDOCS_SELF_DOC_REFERENCE_TU
    "${CMAKE_CURRENT_BINARY_DIR}/mrdocs-self-doc-reference.cpp")
set(MRDOCS_SELF_DOC_REFERENCE_DB
    "${CMAKE_CURRENT_BINARY_DIR}/reference/compile_commands.json")
set(MRDOCS_SELF_DOC_REFERENCE_CONTENT
    "// This file is generated automatically by CMake\n\n")
foreach (header IN LISTS MRDOCS_SELF_DOC_REFERENCE_HEADERS)
    file(TO_CMAKE_PATH "${header}" header)
    string(APPEND MRDOCS_SELF_DOC_REFERENCE_CONTENT
        "#include \"${header}\"\n")
endforeach ()
file(WRITE "${MRDOCS_SELF_DOC_REFERENCE_TU}"
    "${MRDOCS_SELF_DOC_REFERENCE_CONTENT}")

set(MRDOCS_SELF_DOC_REFERENCE_INCLUDES
    "$<TARGET_PROPERTY:mrdocs-core-headers,INTERFACE_INCLUDE_DIRECTORIES>"
    # Where the source files of the library find their own headers.
    "$<TARGET_PROPERTY:mrdocs-core-object-files,INCLUDE_DIRECTORIES>")
set(MRDOCS_SELF_DOC_REFERENCE_SYSTEM_INCLUDES
    "$<TARGET_PROPERTY:mrdocs-llvm,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:jerryscript::jerry-core,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:Lua::lua,INTERFACE_INCLUDE_DIRECTORIES>")
# MrDocs keeps the flags of the command that its own compiler accepts, so they
# use the spelling of that compiler: a clang-cl command line that spells an
# option the other way loses it, and `-isystem` and `-std=c++23` are the two
# that differ.
if (MSVC)
    set(MRDOCS_SELF_DOC_REFERENCE_INCLUDE_FLAG "/I")
    set(MRDOCS_SELF_DOC_REFERENCE_SYSTEM_INCLUDE_FLAG "-external:I")
    set(MRDOCS_SELF_DOC_REFERENCE_STANDARD_FLAG "/std:c++latest")
else ()
    set(MRDOCS_SELF_DOC_REFERENCE_INCLUDE_FLAG "-I")
    set(MRDOCS_SELF_DOC_REFERENCE_SYSTEM_INCLUDE_FLAG "-isystem")
    set(MRDOCS_SELF_DOC_REFERENCE_STANDARD_FLAG "-std=c++23")
endif ()
# MrDocs asks the compiler in the command for the standard library it finds on
# its own, and the toolchain of an Apple platform finds none until the command
# names a system SDK, so the command carries the one the compiler is built
# against, as the commands of the build do. The variable that holds it is empty
# in a directory scope, which leaves the SDK to the developer tools.
set(MRDOCS_SELF_DOC_REFERENCE_PLATFORM_FLAGS)
if (APPLE)
    foreach (arch IN LISTS CMAKE_OSX_ARCHITECTURES)
        list(APPEND MRDOCS_SELF_DOC_REFERENCE_PLATFORM_FLAGS
            "-arch" "${arch}")
    endforeach ()
    set(MRDOCS_SELF_DOC_SYSROOT "${CMAKE_OSX_SYSROOT}")
    if (NOT MRDOCS_SELF_DOC_SYSROOT)
        find_program(MRDOCS_SELF_DOC_SDK_PATH xcrun)
        if (MRDOCS_SELF_DOC_SDK_PATH)
            execute_process(
                COMMAND "${MRDOCS_SELF_DOC_SDK_PATH}" --show-sdk-path
                OUTPUT_VARIABLE MRDOCS_SELF_DOC_SYSROOT
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
        endif ()
    endif ()
    if (MRDOCS_SELF_DOC_SYSROOT)
        list(APPEND MRDOCS_SELF_DOC_REFERENCE_PLATFORM_FLAGS
            "-isysroot" "${MRDOCS_SELF_DOC_SYSROOT}")
    endif ()
endif ()
# The command names this build's compiler, which MrDocs runs to find the
# system include paths of the toolchain.
#
# The database names every argument on its own, so a compiler or an include
# path with a space stays one argument: a joined `-I` list would split
# `C:/Program Files/.../cl.exe` or a checkout under a directory with a space.
# The `-I` form keeps the flag and the path together, while `-isystem` needs
# them apart.
set(MRDOCS_SELF_DOC_REFERENCE_INCLUDE_ARGS
    "${MRDOCS_SELF_DOC_REFERENCE_INCLUDE_FLAG}$<JOIN:${MRDOCS_SELF_DOC_REFERENCE_INCLUDES},;${MRDOCS_SELF_DOC_REFERENCE_INCLUDE_FLAG}>")
set(MRDOCS_SELF_DOC_REFERENCE_SYSTEM_ARGS
    "${MRDOCS_SELF_DOC_REFERENCE_SYSTEM_INCLUDE_FLAG};$<JOIN:${MRDOCS_SELF_DOC_REFERENCE_SYSTEM_INCLUDES},;${MRDOCS_SELF_DOC_REFERENCE_SYSTEM_INCLUDE_FLAG};>")
set(MRDOCS_SELF_DOC_REFERENCE_ARGUMENTS
    "${CMAKE_CXX_COMPILER}"
    ${MRDOCS_SELF_DOC_REFERENCE_PLATFORM_FLAGS}
    "${MRDOCS_SELF_DOC_REFERENCE_STANDARD_FLAG}"
    ${MRDOCS_SELF_DOC_REFERENCE_INCLUDE_ARGS}
    ${MRDOCS_SELF_DOC_REFERENCE_SYSTEM_ARGS}
    "-c"
    "${MRDOCS_SELF_DOC_REFERENCE_TU}")
file(GENERATE
    OUTPUT "${MRDOCS_SELF_DOC_REFERENCE_DB}"
    CONTENT
"[{
  \"directory\": \"${CMAKE_CURRENT_BINARY_DIR}\",
  \"file\": \"${MRDOCS_SELF_DOC_REFERENCE_TU}\",
  \"arguments\": [\"$<JOIN:${MRDOCS_SELF_DOC_REFERENCE_ARGUMENTS},\",\">\"]
}]
")

# The inputs of the run over the sources: the directories the configuration
# lists (docs/mrdocs.yml) and src/. The checks read the whole corpus, and a run
# that holds src/ alone leaves the public classes without the members their
# sources define, which the export-marker check reads as a class with no member
# defined in a source file.
set(MRDOCS_SELF_DOC_SRC_INPUTS)
foreach (input IN ITEMS
    "${CMAKE_SOURCE_DIR}/include"
    "${CMAKE_SOURCE_DIR}/libs/dom/include"
    "${CMAKE_SOURCE_DIR}/libs/handlebars/include"
    "${CMAKE_SOURCE_DIR}/libs/polyfill/include"
    "${CMAKE_SOURCE_DIR}/src")
    list(APPEND MRDOCS_SELF_DOC_SRC_INPUTS "--input=${input}")
endforeach ()

add_test(NAME mrdocs-self-doc-src
    COMMAND mrdocs ${MRDOCS_SELF_DOC_ARGS}
        "--compilation-database=${MRDOCS_SELF_DOC_REFERENCE_DB}"
        ${MRDOCS_SELF_DOC_SRC_INPUTS}
        "--output=${MRDOCS_SELF_DOC_OUTPUT}-src"
        # The configuration hides the finalizers and the members of the
        # classes in a `detail` namespace, which the checks have to see
        "--exclude-symbols="
        "--implementation-defined=**mrdocs_*_descriptor_fn"
        --extract-private=true
        --warn-if-undocumented=false
        --warn-no-paramdoc=false
        --warn-unnamed-param=false
        --warn-if-undoc-enum-val=false
        --warn-if-doc-error=false
        --warn-broken-ref=false)

# The export-marker check run over the cases in export-markers/: the errors it
# reports must be the ones in expected.txt, and a MRDOCS_VISIBLE on a member or
# a function must stop the parse. The script joins the arguments with `|`,
# since a list does not survive a command line.
set(MRDOCS_EXPORT_MARKERS_ARGS
    ${MRDOCS_BUILTIN_DIR_ARGS}
    "--config=${CMAKE_CURRENT_SOURCE_DIR}/export-markers/mrdocs.yml"
    "--addons-supplemental=${CMAKE_CURRENT_SOURCE_DIR}/addons"
    --non-standard-attributes=true
    --extract-private=true
    --generator=noop)
list(JOIN MRDOCS_EXPORT_MARKERS_ARGS "|" MRDOCS_EXPORT_MARKERS_ARGS)
add_test(NAME mrdocs-self-doc-export-markers
    COMMAND ${CMAKE_COMMAND}
        "-DMRDOCS=$<TARGET_FILE:mrdocs>"
        "-DMRDOCS_ARGS=${MRDOCS_EXPORT_MARKERS_ARGS}"
        "-DCASES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/export-markers"
        "-DOUTPUT_DIR=${CMAKE_BINARY_DIR}/docs/self-reference-export-markers"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/export-markers/CheckExportMarkers.cmake")
