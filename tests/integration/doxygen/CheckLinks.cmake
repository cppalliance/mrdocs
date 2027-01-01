#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs

# What the two round trips share: running a tool and checking the links of a
# page. Include it, then call the functions.

# The location both tools link under. The tool that reads the tagfile is
# told this location, so each link it writes starts with it.
set(LIBRARY_LOCATION "https://lib.example/")

# Run a command and stop the script with its output when it does not exit with
# zero.
#
#   run_tool(<what it does> <command> [<argument>...])
function(run_tool what)
    execute_process(
        COMMAND ${ARGN}
        RESULT_VARIABLE status
        OUTPUT_VARIABLE output
        ERROR_VARIABLE output)
    if (NOT status EQUAL 0)
        message(FATAL_ERROR "${what} exited with status ${status}:\n${output}")
    endif ()
    set(tool_output "${output}" PARENT_SCOPE)
endfunction()

# The links of a page that go to the library, as `href|text` items. The text
# is the one of the reference without its spaces, so `lib::box< int >` and
# `lib::box<int>` are the same reference. Doxygen puts the reference in an
# anchor of the class `elRef`, and MrDocs wraps it in `code`.
#
#   page_links(<html file> <out variable>)
function(page_links page out)
    file(READ "${page}" html)
    # A `;` would split the list
    string(REPLACE ";" "" html "${html}")
    string(REGEX MATCHALL
        "<a [^>]*href=\"${LIBRARY_LOCATION}[^\"]*\"[^>]*>(<code>)?[^<]*(</code>)?</a>"
        anchors "${html}")
    set(links)
    foreach (anchor IN LISTS anchors)
        string(REGEX REPLACE
            "^<a [^>]*href=\"([^\"]*)\"[^>]*>(<code>)?([^<]*)(</code>)?</a>$"
            "\\1|\\3" link "${anchor}")
        string(REPLACE "&lt" "<" link "${link}")
        string(REPLACE "&gt" ">" link "${link}")
        string(REPLACE " " "" link "${link}")
        list(APPEND links "${link}")
    endforeach ()
    set(${out} "${links}" PARENT_SCOPE)
endfunction()

# Compare the links of a page with what is expected of each reference.
#
#   check_links(<links> <expected> <distinct>)
#
# `<expected>` is a list of `reference|regular expression of the target`, the
# regular expression matching the location and the page, with the anchor as
# the regular expression says. `<distinct>` is a list of groups, each a
# `,`-separated list of references that must link to different targets, as the
# overloads of one function do. A reference with no link, a link to another
# target and two references of a group that share a target are each a failure
# that names the reference.
function(check_links links expected distinct)
    set(failures)
    set(targets)
    foreach (item IN LISTS expected)
        string(REPLACE "|" ";" item "${item}")
        list(GET item 0 reference)
        list(GET item 1 pattern)
        string(REPLACE " " "" key "${reference}")
        set(found FALSE)
        foreach (link IN LISTS links)
            string(REPLACE "|" ";" link "${link}")
            list(GET link 1 text)
            if (text STREQUAL key)
                list(GET link 0 href)
                set(found TRUE)
                break()
            endif ()
        endforeach ()
        if (NOT found)
            list(APPEND failures "'${reference}' has no link to the library")
            continue()
        endif ()
        if (NOT href MATCHES "^${LIBRARY_LOCATION}${pattern}$")
            list(APPEND failures
                "'${reference}' links to ${href}, expected ${LIBRARY_LOCATION}${pattern}")
        endif ()
        set(target_of_${key} "${href}")
        list(APPEND targets "${key}")
    endforeach ()
    foreach (group IN LISTS distinct)
        string(REPLACE "," ";" group "${group}")
        set(seen)
        foreach (reference IN LISTS group)
            string(REPLACE " " "" key "${reference}")
            if (NOT DEFINED target_of_${key})
                continue()
            endif ()
            if (target_of_${key} IN_LIST seen)
                list(APPEND failures
                    "'${reference}' links to ${target_of_${key}}, which another reference of its group links to")
            endif ()
            list(APPEND seen "${target_of_${key}}")
        endforeach ()
    endforeach ()
    if (failures)
        list(JOIN failures "\n  " text)
        message(FATAL_ERROR "references that do not link where expected:\n  ${text}")
    endif ()
    list(LENGTH expected n)
    message(STATUS "${n} references link where expected")
endfunction()
