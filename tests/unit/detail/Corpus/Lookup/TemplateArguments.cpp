//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/Lookup/TemplateArguments.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>
#include <vector>

namespace mrdocs::detail {

struct LookupTemplateArgumentsTest
{
    // Each identifier is in the result once, in the order of the text, and
    // keywords and numbers are not
    static void
    testIdentifiersInExpression()
    {
        using Identifiers = std::vector<std::string_view>;
        BOOST_TEST((
            identifiersInExpression("sizeof(T) * N + N") ==
            Identifiers{"T", "N"}));
        BOOST_TEST((
            identifiersInExpression("lib::max_v<T1, _n> > 0x1F") ==
            Identifiers{"lib", "max_v", "T1", "_n"}));
        BOOST_TEST((
            identifiersInExpression("sizeof(double) * N") ==
            Identifiers{"N"}));
        BOOST_TEST((
            identifiersInExpression("not A and size_t(B) xor_eq") ==
            Identifiers{"A", "B"}));
        BOOST_TEST(identifiersInExpression("true && 3 > 2").empty());
        BOOST_TEST(identifiersInExpression("").empty());
    }

    void
    run()
    {
        testIdentifiersInExpression();
    }
};

TEST_SUITE(
    LookupTemplateArgumentsTest,
    "clang.mrdocs.detail.Corpus.Lookup.TemplateArguments");

} // mrdocs::detail
