//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefDeclSpecifier.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefDeclSpecifier_test
{

using Rule = detail::ParsedRefDeclSpecifier;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("int");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(toString(**read->Type) == "int");
    }
    {
        Expected<Rule> const read = parse<Rule>("const");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(!read->Type);
    }
}

void
testLeftover()
{
    checkStop<Rule>("int*", 3, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("1", 0, "invalid identifier start character");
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
    ParsedRefDeclSpecifier_test,
    "clang.mrdocs.ParseRef.DeclSpecifier");

} // mrdocs
