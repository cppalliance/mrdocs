//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefConversionOperator.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>
#include <mrdocs/Support/Reporter.hpp>
#include <utility>

namespace mrdocs {

struct ParsedRefConversionOperator_test
{

using Rule = detail::ParsedRefConversionOperator;

void
testLeftover()
{
    checkStop<Rule>("operator int()", 12, "trailing characters");
    checkStop<Rule>("operator int x", 12, "trailing characters");
    checkStop<Rule>("operator T*[3]", 11, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("operator", 8, "end of string: expected identifier");
    checkStop<Rule>("operatorbool", 0, "");
}

// A conversion operator reads every type a parameter does
void
testTypes()
{
    std::pair<std::string_view, std::string_view> const cases[] = {
        {"operator bool", "bool"},
        {"operator long", "long"},
        {"operator short", "short"},
        {"operator unsigned", "unsigned int"},
        {"operator unsigned int", "unsigned int"},
        {"operator long long", "long long"},
        {"operator unsigned long long const&",
            "const unsigned long long&"},
        {"operator const T*", "const T*"},
        {"operator T&&", "T&&"},
        {"operator int C::*", "intC::*"}};
    for (auto const& [text, type]: cases)
    {
        Expected<Rule> const read = parse<Rule>(text);
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR_CONTINUE(read);
        BOOST_TEST(toString(**read->Type) == type);
    }
}

void
run()
{
    testTypes();
    testLeftover();
    testFailure();
}

};

TEST_SUITE(
    ParsedRefConversionOperator_test,
    "clang.mrdocs.ParseRef.ConversionOperator");

} // mrdocs
