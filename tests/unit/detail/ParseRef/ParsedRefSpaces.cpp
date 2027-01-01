//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefSpaces.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefSpaces_test
{

using Rule = detail::ParsedRefSpaces;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("");
        BOOST_TEST(read.has_value());
    }
    {
        Expected<Rule> const read = parse<Rule>(" \t\n ");
        BOOST_TEST(read.has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>("  x", 2, "trailing characters");
}

void
run()
{
    testWholeText();
    testLeftover();
}

};

TEST_SUITE(
    ParsedRefSpaces_test,
    "clang.mrdocs.ParseRef.Spaces");

} // mrdocs
