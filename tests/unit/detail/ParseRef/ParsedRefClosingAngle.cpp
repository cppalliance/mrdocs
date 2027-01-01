//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefClosingAngle.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefClosingAngle_test
{

using Rule = detail::ParsedRefClosingAngle;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>(">= 4>");
        BOOST_TEST(read.has_value());
    }
    {
        Expected<Rule> const read = parse<Rule>(">= 2, M == 3>");
        BOOST_TEST(read.has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>(">= 4> a", 5, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>(">=0, int b", 0, "");
    checkStop<Rule>(">=0, int b = x > y", 0, "");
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
    ParsedRefClosingAngle_test,
    "clang.mrdocs.ParseRef.ClosingAngle");

} // mrdocs
