#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

# Golden tests: separate executable; the reference-output harness. Walks
# the fixture corpus under this directory's fixtures/ and runs each test with
# the generator(s) declared in its own configuration. No --generator is
# passed, so each test sets its format.
file(GLOB_RECURSE GOLDEN_TEST_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/*.hpp)
# fixtures/ holds the corpus consumed by the harness (input .cpp compiled by
# mrdocs at test time), not sources of this executable. Keep them out of the
# harness build.
list(FILTER GOLDEN_TEST_SOURCES EXCLUDE REGEX "/fixtures/")
add_executable(mrdocs-golden-tests ${GOLDEN_TEST_SOURCES})
target_include_directories(mrdocs-golden-tests PUBLIC
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include/>"
    "$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include/>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
# The harness exercises private library internals. Expose the source
# (and generated) tree so they include those as <mrdocs/...> rather
# than reaching in with ../../src/mrdocs/... relative paths. The
# public include/ above is searched first, so public headers win.
target_include_directories(mrdocs-golden-tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_BINARY_DIR}/src")
target_link_libraries(mrdocs-golden-tests PUBLIC mrdocs-core-object-files test_suite)
# The harness uses MrDocs's private headers, some of which include LLVM.
target_link_libraries(mrdocs-golden-tests PRIVATE mrdocs-llvm)
if (MRDOCS_CLANG)
    target_compile_options(mrdocs-golden-tests PRIVATE -Wno-covered-switch-default)
endif ()
target_compile_definitions(mrdocs-golden-tests PRIVATE -DMRDOCS_TEST_FILES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

# The sources #include the generated <mrdocs/ConfigSchema.hpp>
if (TARGET mrdocs-codegen)
    add_dependencies(mrdocs-golden-tests mrdocs-codegen)
endif ()

add_test(NAME mrdocs-golden-tests
    COMMAND
        mrdocs-golden-tests
        --action=test
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
        ${MRDOCS_BUILTIN_DIR_ARGS}
        --log-level=warn
)
foreach (action IN ITEMS test create update)
    add_custom_target(mrdocs-${action}-test-fixtures-all
        COMMAND
            mrdocs-golden-tests
            --action=${action}
            "${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
            ${MRDOCS_BUILTIN_DIR_ARGS}
            --log-level=warn
        DEPENDS mrdocs-golden-tests
    )
endforeach ()

# XML lint: validate the golden XML fixtures against the RELAX NG schema. The
# schema is reflected from MrDocs's own DOM types by the script-driven `schema`
# generator (docs/mrdocs/extensions/schema.js) and committed at
# schemas/generators/mrdocs.rng, so no trang/Java conversion step is needed.
# Only *.xml files are checked. The input tagfiles are left out because Doxygen
# writes elements and attributes the schema does not allow; the tagfiles MrDocs
# writes are validated against the Tagfile grammar. The paths are relative to
# the fixtures because Windows limits a command to 32767 characters.
if (MRDOCS_BUILD_STRICT_TESTS)
    find_package(LibXml2 REQUIRED)
else ()
    find_package(LibXml2)
endif()
if (LibXml2_FOUND)
    file(GLOB_RECURSE XML_SOURCES
        RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/fixtures
        CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/*.xml)
    list(FILTER XML_SOURCES EXCLUDE REGEX "\\.bad\\.xml$")
    list(FILTER XML_SOURCES EXCLUDE REGEX
         "^(config/(input-tagfiles|use-cppreference-tagfile)|snippets/options/input-tagfiles)/.*\\.tag\\.xml$")
    add_test(NAME xml-lint
             COMMAND ${LIBXML2_XMLLINT_EXECUTABLE} --dropdtd --noout
             --relaxng ${PROJECT_SOURCE_DIR}/docs/modules/ROOT/attachments/schemas/generators/mrdocs.rng ${XML_SOURCES}
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/fixtures)
endif()

# Schema up-to-date check: reflect the DOM schema from MrDocs's own types with
# the `schema` generator and confirm the committed artifacts (mrdocs.rng, the
# JSON schema, and the reference partial) match. Sits beside xml-lint since both
# guard the same reflected schema. It mirrors the mrdocs-self-doc invocation so
# extraction is identical, and shells out to a bash helper, so it is skipped
# where bash is unavailable (Windows).
find_program(BASH_PROGRAM bash)
if (BASH_PROGRAM AND NOT WIN32)
    # generate-schema.sh passes --addons itself (ADDONS env); feed the remaining
    # built-in dir flags through MRDOCS_EXTRA_ARGS as a space-separated string.
    set(_schema_extra_args ${MRDOCS_BUILTIN_DIR_ARGS})
    list(FILTER _schema_extra_args EXCLUDE REGEX "^--addons=")
    string(REPLACE ";" " " _schema_extra_args "${_schema_extra_args}")
    add_test(NAME schema-check
        COMMAND ${BASH_PROGRAM} "${PROJECT_SOURCE_DIR}/utils/codegen/generate-schema.sh" --check)
    set_tests_properties(schema-check PROPERTIES ENVIRONMENT
        "MRDOCS=$<TARGET_FILE:mrdocs>;ADDONS=${PROJECT_SOURCE_DIR}/data/mrdocs/addons;MRDOCS_INPUT=${PROJECT_SOURCE_DIR}/CMakeLists.txt;MRDOCS_EXTRA_ARGS=${_schema_extra_args} --concurrency=16")
endif()
