//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

// The check the tests of the reference parser rules share.

#ifndef MRDOCS_TEST_UNIT_DETAIL_PARSEREF_CHECKSTOP_HPP
#define MRDOCS_TEST_UNIT_DETAIL_PARSEREF_CHECKSTOP_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <test_suite/test_suite.hpp>
#include <cstddef>
#include <string_view>

namespace mrdocs {

/** Check that a rule does not read a whole text, where it stops, and why.

    For the rule of spaces, `checkStop<detail::ParsedRefSpaces>("  x", 2,
    "trailing characters")` passes. An empty `reason` stands for a rule that
    does not match.

    @param text The text to read.
    @param offset The position in the text where the reading stops.
    @param reason The reason of the failure.
*/
template <class Rule>
void
checkStop(
    std::string_view const text,
    std::ptrdiff_t const offset,
    std::string_view const reason)
{
    Rule value;
    ParseResult const result = parse(text, value);
    BOOST_TEST(!result);
    BOOST_TEST(result.ptr - text.data() == offset);
    BOOST_TEST(result.ec.reason() == (reason.empty() ? "no match" : reason));
}

} // mrdocs

#endif // MRDOCS_TEST_UNIT_DETAIL_PARSEREF_CHECKSTOP_HPP
