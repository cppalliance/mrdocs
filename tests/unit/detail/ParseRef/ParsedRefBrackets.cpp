//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefBrackets.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefBrackets_test
{

using Rule = detail::ParsedRefBrackets;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("(a(b))");
        BOOST_TEST(read.has_value());
    }
    {
        Expected<Rule> const read = parse<Rule>("{\")\"}");
        BOOST_TEST(read.has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>("(a)c", 3, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("(a]", 0, "");
    checkStop<Rule>("a", 0, "");
    checkStop<Rule>("((a)", 0, "");
}

void
run()
{
    testWholeText();
    testLeftover();
    testFailure();
}

};

TEST_SUITE(
    ParsedRefBrackets_test,
    "clang.mrdocs.ParseRef.Brackets");

} // mrdocs
