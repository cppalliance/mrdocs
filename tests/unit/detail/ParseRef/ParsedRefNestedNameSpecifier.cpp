//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefNestedNameSpecifier.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefNestedNameSpecifier_test
{

using Rule = detail::ParsedRefNestedNameSpecifier;

void
testWholeText()
{
    {
        Expected<Rule> const read = parse<Rule>("lib::widget::");
        BOOST_TEST(read.has_value());
    }
    {
        Expected<Rule> const read = parse<Rule>("::lib::");
        BOOST_TEST(read.has_value());
    }
    {
        // The arguments of a scope are part of the name, `::` included
        Expected<Rule> const read = parse<Rule>("lib::box<a::b, 2>::");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read && read->Scope);
        Name const& box = **read->Scope;
        BOOST_TEST(box.Identifier == "box");
        BOOST_TEST(box.isSpecialization());
        MRDOCS_CHECK_OR(box.isSpecialization());
        BOOST_TEST(box.asSpecialization().TemplateArgs.size() == 2u);
        BOOST_TEST(toString(box) == "lib::box<a::b, 2>");
    }
    {
        // `template` can precede the name of a member template
        Expected<Rule> const read =
            parse<Rule>("a<int>::template b<char>::");
        BOOST_TEST(read.has_value());
        MRDOCS_CHECK_OR(read && read->Scope);
        BOOST_TEST(toString(**read->Scope) == "a<int>::b<char>");
    }
}

void
testLeftover()
{
    checkStop<Rule>("lib::widget::*", 13, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("int", 0, "");
    checkStop<Rule>("a::b", 0, "");
    // A `<` with no `::` after its `>` starts no scope
    checkStop<Rule>("a<b>", 0, "");
    checkStop<Rule>("a < b", 0, "");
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
    ParsedRefNestedNameSpecifier_test,
    "clang.mrdocs.ParseRef.NestedNameSpecifier");

} // mrdocs
