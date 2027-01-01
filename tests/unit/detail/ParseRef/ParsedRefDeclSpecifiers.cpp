//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefDeclSpecifiers.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefDeclSpecifiers_test
{

using Rule = detail::ParsedRefDeclSpecifiers;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("unsigned long const");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(toString(**read->Type) == "const unsigned long");
    }
}

void
testLeftover()
{
    checkStop<Rule>("long x", 5, "trailing characters");
    checkStop<Rule>("int*", 3, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("signed signed", 0, "multiple 'signed' or 'unsigned' specifiers");
    checkStop<Rule>("long long long", 0, "too many 'long' specifiers");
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
    ParsedRefDeclSpecifiers_test,
    "clang.mrdocs.ParseRef.DeclSpecifiers");

} // mrdocs
