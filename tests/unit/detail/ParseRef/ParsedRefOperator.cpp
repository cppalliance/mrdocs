//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefOperator.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefOperator_test
{

using Rule = detail::ParsedRefOperator;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("operator<<");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Name == "operator<<");
    }
}

void
testLeftover()
{
    checkStop<Rule>("operator<<(int)", 10, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("operator", 8, "expected operator specifier");
    checkStop<Rule>("operator bool", 0, "");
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
    ParsedRefOperator_test,
    "clang.mrdocs.ParseRef.Operator");

} // mrdocs
