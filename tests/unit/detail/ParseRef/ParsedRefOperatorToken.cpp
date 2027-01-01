//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefOperatorToken.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefOperatorToken_test
{

using Rule = detail::ParsedRefOperatorToken;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("<<");
        BOOST_TEST(read.has_value());
    }
    {
        Expected<Rule> const read = parse<Rule>("<=>");
        BOOST_TEST(read.has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>("->x", 2, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("->", 0, "");
    checkStop<Rule>(">", 0, "");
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
    ParsedRefOperatorToken_test,
    "clang.mrdocs.ParseRef.OperatorToken");

} // mrdocs
