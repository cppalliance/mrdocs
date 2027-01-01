//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefIdentifier.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefIdentifier_test
{

using Rule = detail::ParsedRefIdentifier;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("vector");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Name == "vector");
    }
    {
        Expected<Rule> const read = parse<Rule>(" vector");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Name == "vector");
    }
}

void
testLeftover()
{
    checkStop<Rule>("vector<int>", 6, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("1a", 0, "invalid identifier start character");
    checkStop<Rule>(" ", 1, "end of string: expected identifier");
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
    ParsedRefIdentifier_test,
    "clang.mrdocs.ParseRef.Identifier");

} // mrdocs
