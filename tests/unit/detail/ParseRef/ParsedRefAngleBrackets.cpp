//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefAngleBrackets.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefAngleBrackets_test
{

using Rule = detail::ParsedRefAngleBrackets;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("<a < b> >");
        BOOST_TEST(read.has_value());
    }
    {
        Expected<Rule> const read = parse<Rule>("<(a>b)>");
        BOOST_TEST(read.has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>("<a>, 1", 3, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("<a)>", 0, "");
    checkStop<Rule>("<<", 0, "");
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
    ParsedRefAngleBrackets_test,
    "clang.mrdocs.ParseRef.AngleBrackets");

} // mrdocs
