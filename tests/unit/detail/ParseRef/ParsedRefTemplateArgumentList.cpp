//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefTemplateArgumentList.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefTemplateArgumentList_test
{

using Rule = detail::ParsedRefTemplateArgumentList;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("<int, N * 2>");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Arguments.size() == 2u);
    }
    {
        Expected<Rule> const read = parse<Rule>("<>");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Arguments.empty());
    }
}

void
testLeftover()
{
    checkStop<Rule>("<int>::x", 5, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("<int,>", 5, "expected template argument");
    checkStop<Rule>("<int", 4, "expected '>'");
    checkStop<Rule>("<a < b>", 7, "expected '>'");
    checkStop<Rule>("<", 1, "expected '>'");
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
    ParsedRefTemplateArgumentList_test,
    "clang.mrdocs.ParseRef.TemplateArgumentList");

} // mrdocs
