//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../TestProject.hpp"
#include <mrdocs/Metadata/Finalizers/detail/areAliasesOfSame.hpp>
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string>
#include <string_view>

namespace mrdocs::detail {

struct AreAliasesOfSameTest
{
    // Each case declares `x` in `lib::v2` and in `lib`
    void
    testMembers()
    {
        struct Case
        {
            std::string_view inlineMember;
            std::string_view member;
            bool expected;
        };
        static constexpr Case cases[] = {
            {"using x = int;", "using x = int;", true},
            {"using x = I;", "using x = int;", true},
            {"using x = int;", "using x = long;", false},
            {"namespace x = o;", "namespace x = o;", true},
            {"namespace x = o;", "namespace x = p;", false},
            {"struct x {};", "using x = v2::x;", false},
            {"template <class T> using x = T;", "template <class T> using x = T;", false}};
        for (Case const& c : cases)
        {
            Corpus const corpus = buildTestCorpus(
                "namespace o { struct x {}; }\n"
                "namespace p { struct x {}; }\n"
                "namespace lib {\n"
                "template <class T> struct box {};\n"
                "using I = int;\n"
                "inline namespace v2 { " + std::string(c.inlineMember) + " }\n"
                + std::string(c.member) + "\n"
                "}\n");
            Symbol const& inlineMember = corpus.lookup("lib::v2::x").value();
            Symbol const& member = corpus.lookup("lib::x").value();
            BOOST_TEST(inlineMember.id != member.id);
            BOOST_TEST_EQ(
                areAliasesOfSame(corpus, inlineMember, member), c.expected);
        }
    }


    // The text of both types is `y`, and each one is the class of its
    // namespace
    void
    testTypesWithOneText()
    {
        Corpus const corpus = buildTestCorpus(
            "namespace lib {\n"
            "struct y {};\n"
            "using x = y;\n"
            "inline namespace v2 { struct y {}; using x = y; }\n"
            "}\n");
        BOOST_TEST(!areAliasesOfSame(
            corpus,
            corpus.lookup("lib::v2::x").value(),
            corpus.lookup("lib::x").value()));
    }

    void
    run()
    {
        testMembers();
        testTypesWithOneText();
    }
};

TEST_SUITE(
    AreAliasesOfSameTest,
    "clang.mrdocs.Metadata.Finalizers.detail.areAliasesOfSame");

} // mrdocs::detail
