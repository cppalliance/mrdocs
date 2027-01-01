//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefParenthesizedDeclarator.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefParenthesizedDeclarator_test
{

using Rule = detail::ParsedRefParenthesizedDeclarator;

void
testLeftover()
{
    checkStop<Rule>("(*x)", 1, "trailing characters");
    checkStop<Rule>("(x)", 1, "trailing characters");
    checkStop<Rule>("(C::*x)", 1, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("(int)", 1, "");
    checkStop<Rule>("(A, int)", 1, "");
    checkStop<Rule>("()", 1, "");
}

void
run()
{
    testLeftover();
    testFailure();
}

};

TEST_SUITE(
    ParsedRefParenthesizedDeclarator_test,
    "clang.mrdocs.ParseRef.ParenthesizedDeclarator");

} // mrdocs
