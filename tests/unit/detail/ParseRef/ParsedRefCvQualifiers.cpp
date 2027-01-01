//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefCvQualifiers.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefCvQualifiers_test
{

using Rule = detail::ParsedRefCvQualifiers;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("const volatile");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(read->IsConst);
        BOOST_TEST(read->IsVolatile);
    }
}

void
testLeftover()
{
    checkStop<Rule>("const x", 6, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("const const", 11, "multiple 'const' qualifiers");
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
    ParsedRefCvQualifiers_test,
    "clang.mrdocs.ParseRef.CvQualifiers");

} // mrdocs
