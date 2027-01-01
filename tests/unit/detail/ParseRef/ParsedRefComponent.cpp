//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefComponent.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>
#include <mrdocs/detail/ParseRef.hpp>
#include <mrdocs/Metadata/TArg.hpp>

namespace mrdocs {

struct ParsedRefComponent_test
{

using Rule = detail::ParsedRefComponent;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("vector<int>");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Name == "vector");
        BOOST_TEST(read->TemplateArguments.size() == 1u);
    }
    {
        Expected<Rule> const read = parse<Rule>("~ vector");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Name == "~ vector");
    }
    {
        Expected<Rule> const read = parse<Rule>("operator unsigned long");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->isConversion());
    }
}

void
testLeftover()
{
    checkStop<Rule>("vector<int>::x", 11, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("1", 0, "invalid identifier start character");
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
    ParsedRefComponent_test,
    "clang.mrdocs.ParseRef.Component");

} // mrdocs
