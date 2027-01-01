//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefUnit.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefUnit_test
{

using Rule = detail::ParsedRefUnit;

void
testWholeText()
{
    for (std::string_view const text: {"<<", "','", "(a(b))", "[>]"})
    {
        BOOST_TEST(parse<Rule>(text).has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>("->x", 2, "trailing characters");
    checkStop<Rule>("(a > b)>", 7, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("a", 0, "");
    checkStop<Rule>(">", 0, "");
    checkStop<Rule>("(a>", 0, "");
    checkStop<Rule>("'a", 0, "");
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
    ParsedRefUnit_test,
    "clang.mrdocs.ParseRef.Unit");

} // mrdocs
