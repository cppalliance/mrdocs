#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

# The warning about a documented declaration that names a filtered symbol. A
# warning is not a generated file, so the golden harness cannot see it.
#
# Runs mrdocs with a configuration file of this directory and --warn-as-error,
# so the run is clean only if nothing is reported.
function (mrdocs_add_filtered_api_test name config)
    add_test(NAME ${name}
        COMMAND mrdocs
            "--config=${CMAKE_CURRENT_SOURCE_DIR}/${config}"
            ${MRDOCS_BUILTIN_DIR_ARGS}
            "--output=${CMAKE_CURRENT_BINARY_DIR}/${name}"
            --generator=noop
            --warn-as-error
            ${ARGN})
endfunction ()

# The input names a filtered symbol in each position the warning covers, and
# nothing else in it emits a warning, so the run fails.
mrdocs_add_filtered_api_test(mrdocs-warn-filtered-in-public-api
    filtered-in-public-api/mrdocs.yml)
set_tests_properties(mrdocs-warn-filtered-in-public-api PROPERTIES WILL_FAIL TRUE)

# With the warning turned off, the same run is clean.
mrdocs_add_filtered_api_test(mrdocs-quiet-filtered-in-public-api
    filtered-in-public-api/mrdocs.yml --warn-if-filtered-in-public-api=false)

# The failure above is satisfied by any one warning, so each position is also
# checked on its own, as the declaration in the input that names a filtered
# symbol there and the symbol it names.
function (mrdocs_expect_filtered_in_public_api position referrer target)
    mrdocs_add_filtered_api_test(mrdocs-warn-filtered-${position}
        filtered-in-public-api/mrdocs.yml)
    set_tests_properties(mrdocs-warn-filtered-${position} PROPERTIES
        PASS_REGULAR_EXPRESSION "'${referrer}' names '${target}'")
endfunction ()
mrdocs_expect_filtered_in_public_api(base-class T detail::my_shame)
mrdocs_expect_filtered_in_public_api(return-type publicFunction detail::my_shame)
mrdocs_expect_filtered_in_public_api(parameter takeShame detail::my_shame)
mrdocs_expect_filtered_in_public_api(alias shame_alias detail::my_shame)
mrdocs_expect_filtered_in_public_api(variable shameVariable detail::my_shame)
mrdocs_expect_filtered_in_public_api(data-member holder::member detail::my_shame)
mrdocs_expect_filtered_in_public_api(template-argument boxedShame detail::my_shame)
mrdocs_expect_filtered_in_public_api(specialization makeImpl detail::impl)

# The positions where a filtered symbol is named but must not be reported: a
# private base, a symbol marked `@implementationdefined`, a specialization of a
# documented template and a member reached through one.
mrdocs_add_filtered_api_test(mrdocs-unreported-filtered-in-public-api
    filtered-not-reported/mrdocs.yml)

# A symbol from a header outside the inputs is not reported.
mrdocs_add_filtered_api_test(mrdocs-ignore-filtered-outside-inputs
    filtered-outside-inputs/mrdocs.yml)

# The twin of the test above: the same input, with the vendor directory among
# the inputs but excluded, is reported.
mrdocs_add_filtered_api_test(mrdocs-warn-filtered-excluded-input
    filtered-outside-inputs/excluded-input.yml)
set_tests_properties(mrdocs-warn-filtered-excluded-input PROPERTIES
    PASS_REGULAR_EXPRESSION "'makeWidget' names 'vendor::widget'")

# Every test of this directory belongs to the integration category.
get_property(mrdocs_diagnostics_tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${mrdocs_diagnostics_tests} PROPERTIES LABELS integration)
