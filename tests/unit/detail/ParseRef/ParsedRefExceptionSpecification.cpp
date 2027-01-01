//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefExceptionSpecification.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefExceptionSpecification_test
{

using Rule = detail::ParsedRefExceptionSpecification;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("noexcept(N > 0)");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Value.Operand == "N > 0");
    }
    {
        Expected<Rule> const read = parse<Rule>("throw()");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Value.Operand == "true");
    }
    {
        Expected<Rule> const read = parse<Rule>("");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Value.Implicit);
    }
}

void
testLeftover()
{
    checkStop<Rule>("noexcept -> int", 9, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("throw", 5, "expected '(...)' in 'throw' exception specification");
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
    ParsedRefExceptionSpecification_test,
    "clang.mrdocs.ParseRef.ExceptionSpecification");

} // mrdocs
