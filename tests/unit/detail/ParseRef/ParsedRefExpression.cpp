//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefExpression.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefExpression_test
{

using Rule = detail::ParsedRefExpression;

void
testLeftover()
{
    checkStop<Rule>("a>", 1, "trailing characters");
    checkStop<Rule>("(a > b)>", 7, "trailing characters");
    checkStop<Rule>("a >= b>", 6, "trailing characters");
    checkStop<Rule>("x << 2, int>", 6, "trailing characters");
    checkStop<Rule>("','>", 3, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("a", 1, "");
    checkStop<Rule>("a)", 1, "");
    checkStop<Rule>("a<b", 1, "");
    // An opener with no partner is no character
    checkStop<Rule>("a(b>", 1, "");
}

void
run()
{
    testLeftover();
    testFailure();
}

};

TEST_SUITE(
    ParsedRefExpression_test,
    "clang.mrdocs.ParseRef.Expression");

} // mrdocs
