//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Support/Describe/Describe.hpp>
#include <test_suite/test_suite.hpp>
#include <string>
#include <type_traits>

namespace mrdocs {
namespace {

// ------------------------------------------------------------------
// Fixture types
// ------------------------------------------------------------------
//
// Toy class hierarchies described with the variadic and the
// BEGIN/END forms of `MRDOCS_DESCRIBE_DERIVED`, plus one base with no
// derived classes and one type that is not described.

// Variadic form.
struct VBase {};
struct VFoo : VBase {};
struct VBar : VBase {};
struct VBaz : VBase {};

// BEGIN/END form.
struct BBase {};
struct BAlpha : BBase {};
struct BBeta : BBase {};

// Empty list (the base is described, but has no derived classes).
struct EBase {};

// Not described.
struct NotDescribed {};

// The descriptions live in the same (anonymous) namespace as the
// fixtures so ADL on the base type can find the descriptor
// function. The function has internal linkage, which is fine
// here: it's only consumed by `decltype` in this TU.

MRDOCS_DESCRIBE_DERIVED(VBase, VFoo, VBar, VBaz)

MRDOCS_DESCRIBE_DERIVED(EBase)

#define INFO(Name) MRDOCS_DERIVED_ENTRY(BBase, B##Name)
MRDOCS_DESCRIBE_DERIVED_BEGIN(BBase)
INFO(Alpha)
INFO(Beta)
MRDOCS_DESCRIBE_DERIVED_END(BBase)
#undef INFO

// ------------------------------------------------------------------
// has_describe_derived
// ------------------------------------------------------------------

struct TraitTest
{
    void test_true_for_variadic()
    {
        BOOST_TEST(describe::has_describe_derived<VBase>::value);
    }

    void test_true_for_begin_end()
    {
        BOOST_TEST(describe::has_describe_derived<BBase>::value);
    }

    void test_true_for_empty_list()
    {
        BOOST_TEST(describe::has_describe_derived<EBase>::value);
    }

    void test_false_for_undescribed_class()
    {
        BOOST_TEST(!describe::has_describe_derived<NotDescribed>::value);
    }
};

// ------------------------------------------------------------------
// describe_derived and for_each
// ------------------------------------------------------------------

struct IterationTest
{
    void test_count_variadic()
    {
        int n = 0;
        describe::for_each(
            describe::describe_derived<VBase>{},
            [&](auto) { ++n; });
        BOOST_TEST(n == 3);
    }

    void test_count_begin_end()
    {
        int n = 0;
        describe::for_each(
            describe::describe_derived<BBase>{},
            [&](auto) { ++n; });
        BOOST_TEST(n == 2);
    }

    void test_count_empty()
    {
        int n = 0;
        describe::for_each(
            describe::describe_derived<EBase>{},
            [&](auto) { ++n; });
        BOOST_TEST(n == 0);
    }

    void test_order_preserved_variadic()
    {
        // Each class contributes a digit; we verify they arrive in
        // the order they were listed in the macro invocation.
        std::string seen;
        describe::for_each(
            describe::describe_derived<VBase>{},
            [&](auto descriptor)
            {
                using D = typename
                    std::decay_t<decltype(descriptor)>::type;
                if constexpr (std::is_same_v<D, VFoo>)
                {
                    seen += '0';
                }
                else if constexpr (std::is_same_v<D, VBar>)
                {
                    seen += '1';
                }
                else if constexpr (std::is_same_v<D, VBaz>)
                {
                    seen += '2';
                }
            });
        BOOST_TEST(seen == std::string("012"));
    }

    void test_order_preserved_begin_end()
    {
        std::string seen;
        describe::for_each(
            describe::describe_derived<BBase>{},
            [&](auto descriptor)
            {
                using D = typename
                    std::decay_t<decltype(descriptor)>::type;
                if constexpr (std::is_same_v<D, BAlpha>)
                {
                    seen += '0';
                }
                else if constexpr (std::is_same_v<D, BBeta>)
                {
                    seen += '1';
                }
            });
        BOOST_TEST(seen == std::string("01"));
    }
};

// ------------------------------------------------------------------

struct DescribeTest
{
    void run()
    {
        TraitTest trait;
        trait.test_true_for_variadic();
        trait.test_true_for_begin_end();
        trait.test_true_for_empty_list();
        trait.test_false_for_undescribed_class();

        IterationTest iter;
        iter.test_count_variadic();
        iter.test_count_begin_end();
        iter.test_count_empty();
        iter.test_order_preserved_variadic();
        iter.test_order_preserved_begin_end();
    }
};

} // namespace

TEST_SUITE(
    DescribeTest,
    "clang.mrdocs.Support.Describe");

} // namespace mrdocs
