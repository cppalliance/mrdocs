//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefType.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefType_test
{

using Rule = detail::ParsedRefType;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("int (&)[3]");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(toString(**read->Value) == "int(&)[3]");
    }
}

void
testLeftover()
{
    checkStop<Rule>("int, long", 3, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("const const int", 0, "multiple 'const' specifiers");
    checkStop<Rule>(")", 0, "expected parameter qualified type");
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
    ParsedRefType_test,
    "clang.mrdocs.ParseRef.Type");

} // mrdocs
