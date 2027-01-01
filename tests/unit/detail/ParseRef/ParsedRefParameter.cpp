//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefParameter.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefParameter_test
{

using Rule = detail::ParsedRefParameter;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("int x[]");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(toString(**read->Type) == "int*");
    }
    {
        Expected<Rule> const read = parse<Rule>("...");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->IsVariadic);
        BOOST_TEST(!read->Type);
    }
}

void
testLeftover()
{
    checkStop<Rule>("int x = 0, int", 9, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>(", int", 0, "expected parameter type");
    checkStop<Rule>("int x =", 7, "expected default argument");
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
    ParsedRefParameter_test,
    "clang.mrdocs.ParseRef.Parameter");

} // mrdocs
