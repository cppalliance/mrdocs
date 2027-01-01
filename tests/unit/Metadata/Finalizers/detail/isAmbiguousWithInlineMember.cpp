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
#include <mrdocs/Metadata/Finalizers/detail/isAmbiguousWithInlineMember.hpp>
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string>
#include <string_view>

namespace mrdocs::detail {

struct IsAmbiguousWithInlineMemberTest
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
            {"void x(int);", "void x(int);", true},
            {"void x(I);", "void x(int);", true},
            {"void x(box<I>);", "void x(box<int>);", true},
            {"void x(int);", "void x(char const*);", false},
            {"struct x {};", "struct x {};", true},
            {"struct x {};", "using x = v2::x;", false},
            {"struct x {};", "using x = v2::x const;", true},
            {"using x = int;", "using x = I;", false},
            {"using x = int;", "using x = long;", true},
            {"template <class T> using x = T;", "template <class T> using x = T;", true},
            {"namespace x = o;", "namespace x = o;", false},
            {"namespace x = o;", "namespace x = p;", true},
            {"using o::x;", "struct x {};", false}};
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
                isAmbiguousWithInlineMember(corpus, inlineMember, member),
                c.expected);
        }
    }


    void
    run()
    {
        testMembers();
    }
};

TEST_SUITE(
    IsAmbiguousWithInlineMemberTest,
    "clang.mrdocs.Metadata.Finalizers.detail.isAmbiguousWithInlineMember");

} // mrdocs::detail
