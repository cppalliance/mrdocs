//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefArrayBounds.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefArrayBounds_test
{

using Rule = detail::ParsedRefArrayBounds;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("[3]");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(*read->Bounds.Value == 3u);
        BOOST_TEST(read->Bounds.Written == "3");
    }
    {
        Expected<Rule> const read = parse<Rule>("[n + 1]");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(!read->Bounds.Value);
        BOOST_TEST(read->Bounds.Written == "n + 1");
    }
    {
        Expected<Rule> const read = parse<Rule>("[18446744073709551615]");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(*read->Bounds.Value == 18446744073709551615u);
    }
    {
        Expected<Rule> const read = parse<Rule>("[18446744073709551616]");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(!read->Bounds.Value);
        BOOST_TEST(read->Bounds.Written == "18446744073709551616");
    }
}

void
testLeftover()
{
    checkStop<Rule>("[3] x", 3, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("[3", 0, "expected ']' in array declarator");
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
    ParsedRefArrayBounds_test,
    "clang.mrdocs.ParseRef.ArrayBounds");

} // mrdocs
