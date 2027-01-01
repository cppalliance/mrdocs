//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefPointerOperator.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefPointerOperator_test
{

using Rule = detail::ParsedRefPointerOperator;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("* const");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Operator == Rule::Kind::Pointer);
        BOOST_TEST(read->IsConst);
    }
    {
        Expected<Rule> const read = parse<Rule>("C::*");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->Operator == Rule::Kind::MemberPointer);
        BOOST_TEST(toString(**read->ParentType) == "C");
    }
    // The annotations of compilers change no type
    for (std::string_view const text:
         {"* __restrict", "* __restrict__ const", "* restrict",
          "* _Nonnull", "* const _Nullable",
          "* _Null_unspecified", "C::* __restrict", "& __restrict"})
    {
        Expected<Rule> const read = parse<Rule>(text);
        BOOST_TEST(read.has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>("*x", 1, "trailing characters");
    checkStop<Rule>("&&x", 2, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("x", 0, "");
    checkStop<Rule>("* const const", 13, "multiple 'const' qualifiers");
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
    ParsedRefPointerOperator_test,
    "clang.mrdocs.ParseRef.PointerOperator");

} // mrdocs
