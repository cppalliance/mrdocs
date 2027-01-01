//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefTemplateArgument.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefTemplateArgument_test
{

using Rule = detail::ParsedRefTemplateArgument;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("const char*");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Value->isType());
    }
    {
        Expected<Rule> const read = parse<Rule>("N * 2");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Value->isConstant());
    }
    {
        Expected<Rule> const read = parse<Rule>("operator->");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Value->isConstant());
    }
}

// A type-id names nothing, so a text with a named declarator is an
// expression, and a function type whose parameters have names is a type
void
testDeclaratorName()
{
    for (std::string_view const text:
         {"a<int>::value && flag", "N * M", "T (*p)[3]"})
    {
        Expected<Rule> const read = parse<Rule>(text);
        BOOST_TEST(read.has_value());
        if (read)
        {
            BOOST_TEST(read->Value->isConstant());
        }
    }
    for (std::string_view const text:
         {"a<int>::value&&", "N *", "void(int x)", "T (*)[3]"})
    {
        Expected<Rule> const read = parse<Rule>(text);
        BOOST_TEST(read.has_value());
        if (read)
        {
            BOOST_TEST(read->Value->isType());
        }
    }
}

void
testLeftover()
{
    checkStop<Rule>("int, long", 3, "trailing characters");
    checkStop<Rule>("a> b", 1, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("int>", 3, "trailing characters");
    checkStop<Rule>("", 0, "expected template argument");
}

void
run()
{
    testWholeText();
    testDeclaratorName();
    testLeftover();
    testFailure();
}

};

TEST_SUITE(
    ParsedRefTemplateArgument_test,
    "clang.mrdocs.ParseRef.TemplateArgument");

} // mrdocs
