//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefTypeName.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace mrdocs {

struct ParsedRefTypeName_test
{

using Rule = detail::ParsedRefTypeName;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("std::vector<int>");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read);
        BOOST_TEST(toString(**read->Value) == "std::vector<int>");
    }
}

// Names that follow template arguments
void
testNameAfterArguments()
{
    for (auto const& [text, written] :
         std::initializer_list<std::pair<std::string_view, std::string_view>>{
             {"std::vector<int>::iterator", "std::vector<int>::iterator"},
             {"a<int>::b<char>::c", "a<int>::b<char>::c"},
             {"a<int> :: b", "a<int>::b"},
             {"a<int>::template b<char>", "a<int>::b<char>"},
             {"a::template b<char>::c", "a::b<char>::c"}})
    {
        Expected<Rule> const read = parse<Rule>(text);
        BOOST_TEST(read.has_value());
        if (read)
        {
            BOOST_TEST(toString(**read->Value) == written);
        }
    }
    // The last name takes no arguments, and the scopes still do
    std::string_view const text = "a<int>::e<x>";
    Rule value;
    ParseResult const result = parse(
        text.data(), text.data() + text.size(), value, {false});
    BOOST_TEST(result);
    MRDOCS_CHECK_OR(result);
    BOOST_TEST(result.ptr - text.data() == 9);
    BOOST_TEST(toString(**value.Value) == "a<int>::e");
}

void
testLeftover()
{
    checkStop<Rule>("std::vector<int> x", 16, "trailing characters");
    checkStop<Rule>("a<x)", 1, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("1", 0, "invalid identifier start character");
    checkStop<Rule>("a::", 3, "end of string: expected identifier");
    checkStop<Rule>("C::*", 3, "invalid identifier start character");
    checkStop<Rule>("a<int>::", 8, "end of string: expected identifier");
}

void
run()
{
    testWholeText();
    testNameAfterArguments();
    testLeftover();
    testFailure();
}

};

TEST_SUITE(
    ParsedRefTypeName_test,
    "clang.mrdocs.ParseRef.TypeName");

} // mrdocs
