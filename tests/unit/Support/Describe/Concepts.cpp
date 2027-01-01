//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Support/Describe/Concepts.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <test_suite/test_suite.hpp>

namespace mrdocs {

// A named namespace, because the descriptor functions that the describe
// macros declare have no definition. In an anonymous namespace, GCC rejects
// them under -Werror=unused-function.
namespace describe_concepts_test {

// Described members, with an empty list of bases and with one base.
struct Root
{
    int first = 0;
};
MRDOCS_DESCRIBE_STRUCT(Root, (), (first))

struct Derived : Root
{
    int second = 0;
};
MRDOCS_DESCRIBE_STRUCT(Derived, (Root), (second))

// Described members, declared as hidden friends of a template.
template <class T>
class Box
{
    T value_{};

public:
    MRDOCS_DESCRIBE_CLASS(Box, (), (value_))
};

// Described with no members.
struct Tag {};
MRDOCS_DESCRIBE_STRUCT(Tag, (), ())

// Bases with a list of derived classes and no described members.
struct Shape {};
struct Circle : Shape {};
MRDOCS_DESCRIBE_DERIVED(Shape, Circle)

struct Leaf {};
MRDOCS_DESCRIBE_DERIVED(Leaf)

// A derived class that is only declared.
struct Node {};
struct Branch;
MRDOCS_DESCRIBE_DERIVED(Node, Branch)

enum class Fill { Solid };
MRDOCS_DESCRIBE_ENUM(Fill, Solid)

struct NotDescribed {};

struct ConceptsTest
{
    void test_has_members()
    {
        static_assert(describe::has_members<Root>);
        static_assert(describe::has_members<Derived>);
        static_assert(describe::has_members<Box<int>>);
        static_assert(describe::has_members<Tag>);
        // An enum is described and has no members.
        static_assert(describe::described<Fill>);
        static_assert(!describe::has_members<Fill>);
        // A list of derived classes describes no members.
        static_assert(!describe::has_members<Shape>);
        static_assert(!describe::has_members<NotDescribed>);
        static_assert(!describe::has_members<int>);
        BOOST_TEST(describe::has_members<Root>);
    }

    // The concept and the trait give one answer.
    template <class... T>
    static consteval bool
    agreesWithTrait()
    {
        return ((describe::has_members<T> ==
            describe::has_describe_members<T>::value) && ...);
    }

    void test_has_members_agrees_with_trait()
    {
        static_assert(agreesWithTrait<
            Root, Derived, Box<int>, Tag, Fill, Shape, NotDescribed, int>());
        BOOST_TEST((agreesWithTrait<Root, NotDescribed>()));
    }

    // `Base` and each class derived from it describe their members.
    template <class Base>
    static consteval bool
    familyHasMembers()
    {
        return []<class... D>(describe::list<D...>)
        {
            return describe::has_members<Base> &&
                (describe::has_members<typename D::type> && ...);
        }(describe::describe_derived<Base>{});
    }

    void test_has_members_of_metadata()
    {
        static_assert(familyHasMembers<Symbol>());
        static_assert(familyHasMembers<Type>());
        static_assert(familyHasMembers<Name>());
        static_assert(familyHasMembers<TArg>());
        static_assert(familyHasMembers<TParam>());
        BOOST_TEST(familyHasMembers<Name>());
    }

    void test_has_bases()
    {
        static_assert(describe::has_bases<Derived>);
        static_assert(describe::has_bases<Root>);
        static_assert(!describe::has_bases<NotDescribed>);
        static_assert(!describe::has_bases<Shape>);
        BOOST_TEST(describe::has_bases<Derived>);
    }

    void test_has_derived()
    {
        static_assert(describe::has_derived<Shape>);
        static_assert(describe::has_derived<Leaf>);
        static_assert(describe::has_derived<Node>);
        static_assert(!describe::has_derived<Circle>);
        static_assert(!describe::has_derived<NotDescribed>);
        // A base described as such says nothing of its derived classes.
        static_assert(!describe::has_derived<Root>);
        BOOST_TEST(describe::has_derived<Shape>);
    }

    void run()
    {
        test_has_members();
        test_has_members_agrees_with_trait();
        test_has_members_of_metadata();
        test_has_bases();
        test_has_derived();
    }
};

} // describe_concepts_test

using describe_concepts_test::ConceptsTest;

TEST_SUITE(
    ConceptsTest,
    "clang.mrdocs.Support.Describe.Concepts");

} // namespace mrdocs
