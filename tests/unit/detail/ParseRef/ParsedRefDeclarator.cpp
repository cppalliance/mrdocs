//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefDeclarator.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefDeclarator_test
{

using Rule = detail::ParsedRefDeclarator;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("* x[3]");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(toString(**read->Type) == "auto*[3]");
    }
}

void
testLeftover()
{
    checkStop<Rule>("*x, y", 2, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("(*x", 0, "expected ')'");
    checkStop<Rule>("& x[3]", 3, "no array holds references or functions");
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
    ParsedRefDeclarator_test,
    "clang.mrdocs.ParseRef.Declarator");

} // mrdocs
