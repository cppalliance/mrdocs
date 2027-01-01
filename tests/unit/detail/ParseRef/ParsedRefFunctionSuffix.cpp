//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefFunctionSuffix.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefFunctionSuffix_test
{

using Rule = detail::ParsedRefFunctionSuffix;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("(int, ...)");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Params.size() == 1u);
        BOOST_TEST(read->IsVariadic);
    }
    {
        Expected<Rule> const read = parse<Rule>("(void)");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Params.empty());
    }
}

void
testLeftover()
{
    checkStop<Rule>("(int) x", 5, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("(int,,)", 5, "expected parameter type");
    checkStop<Rule>("(void, void)", 7, "multiple 'void' parameters");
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
    ParsedRefFunctionSuffix_test,
    "clang.mrdocs.ParseRef.FunctionSuffix");

} // mrdocs
