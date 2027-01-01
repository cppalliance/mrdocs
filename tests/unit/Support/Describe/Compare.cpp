//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Metadata/DocComment/Block/HeadingBlock.hpp>
#include <mrdocs/Metadata/Name.hpp>
#include <mrdocs/Metadata/Symbol/Location.hpp>
#include <mrdocs/Metadata/TArg.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include <mrdocs/Support/Describe/Compare.hpp>
#include <test_suite/test_suite.hpp>
#include <compare>
#include <string_view>
#include <utility>

namespace mrdocs {

// A named namespace, because the descriptor functions that the describe
// macros declare have no definition. In an anonymous namespace, GCC rejects
// them under -Werror=unused-function.
namespace describe_compare_test {

// ------------------------------------------------------------------
// The constraints: which types the functions and operators accept.
// ------------------------------------------------------------------

// A type with no description.
struct PlainPoint
{
    int x = 0;
    int y = 0;
};

// A described type with no derived classes.
struct DescribedPoint
{
    int x = 0;
    int y = 0;
};
MRDOCS_DESCRIBE_STRUCT(DescribedPoint, (), (x, y))

// A type with neither `<=>` nor `==`.
struct Handle
{
    int fd = 0;
};

// A described type with a member that cannot be compared.
struct Holder
{
    Handle handle;
};
MRDOCS_DESCRIBE_STRUCT(Holder, (), (handle))

// A described base with a list of derived classes and no `Kind`.
struct UntaggedFigure
{
    int color = 0;
};
struct UntaggedDisk
    : UntaggedFigure
{
    int radius = 1;
};
MRDOCS_DESCRIBE_STRUCT(UntaggedFigure, (), (color))
MRDOCS_DESCRIBE_STRUCT(UntaggedDisk, (UntaggedFigure), (radius))
MRDOCS_DESCRIBE_DERIVED(UntaggedFigure, UntaggedDisk)

enum class MarkKind { Dot };

// A described base with a `Kind` and no list of derived classes in sight.
struct UnlistedMark
{
    MarkKind Kind = MarkKind::Dot;
};
MRDOCS_DESCRIBE_STRUCT(UnlistedMark, (), (Kind))

// The same base with its list.
struct ListedDot;
struct ListedMark
{
    MarkKind Kind = MarkKind::Dot;
};
struct ListedDot
    : ListedMark
{
    static constexpr MarkKind kind_id = MarkKind::Dot;
    int radius = 1;
};
MRDOCS_DESCRIBE_STRUCT(ListedMark, (), (Kind))
MRDOCS_DESCRIBE_STRUCT(ListedDot, (ListedMark), (radius))
MRDOCS_DESCRIBE_DERIVED(ListedMark, ListedDot)

template <class T>
concept CallsVisit = requires(T const& a) { visit(a, [](auto const&) {}); };

template <class T>
concept CallsCompareMembers = requires(T const& a) { compareMembers<T>(a, a); };

template <class T>
concept CallsEqualMembers = requires(T const& a) { equalMembers<T>(a, a); };

template <class T>
concept HasOrder = requires(T const& a) { a <=> a; };

template <class T>
concept HasEquality = requires(T const& a) { a == a; };

struct ConstraintCompare
{
    // The concept answers by itself, with no other constraint beside it.
    void test_concept()
    {
        static_assert(!comparable_by_description<int>);
        static_assert(!comparable_by_description<PlainPoint>);
        static_assert(comparable_by_description<DescribedPoint>);
        static_assert(!comparable_by_description<UnlistedMark>);
        static_assert(comparable_by_description<ListedMark>);
        static_assert(comparable_by_description<ListedDot>);
    }

    // A type with no description is rejected by overload resolution.
    void test_members_functions()
    {
        static_assert(!CallsCompareMembers<PlainPoint>);
        static_assert(!CallsEqualMembers<PlainPoint>);
        static_assert(CallsCompareMembers<DescribedPoint>);
        static_assert(CallsEqualMembers<DescribedPoint>);
        static_assert(CallsCompareMembers<Symbol>);
        static_assert(CallsEqualMembers<Symbol>);

        DescribedPoint const a{ 1, 2 };
        DescribedPoint const b{ 1, 3 };
        BOOST_TEST(std::is_lt(compareMembers<DescribedPoint>(a, b)));
        BOOST_TEST(!equalMembers<DescribedPoint>(a, b));
    }

    void test_operators()
    {
        // A base with a list of derived classes, a derived class, and
        // types outside any hierarchy.
        static_assert(HasOrder<Symbol>);
        static_assert(HasEquality<Symbol>);
        static_assert(HasOrder<Type>);
        static_assert(HasEquality<Type>);
        static_assert(HasOrder<RecordSymbol>);
        static_assert(HasEquality<RecordSymbol>);
        static_assert(HasOrder<Location>);
        static_assert(HasEquality<Location>);
        static_assert(HasOrder<DescribedPoint>);
        static_assert(HasEquality<DescribedPoint>);

        static_assert(!HasOrder<PlainPoint>);
        static_assert(!HasEquality<PlainPoint>);
        BOOST_TEST(HasOrder<Symbol>);
    }

    // Two references to such a base can be to derived objects that differ,
    // so comparing the members of the base alone is not offered.
    void test_untagged_base()
    {
        static_assert(tagged_base<Symbol>);
        static_assert(CallsVisit<Symbol>);
        static_assert(!tagged_base<RecordSymbol>);
        static_assert(CallsVisit<RecordSymbol>);

        static_assert(describe::has_derived<UntaggedFigure>);
        static_assert(!tagged_base<UntaggedFigure>);
        static_assert(!CallsVisit<UntaggedFigure>);
        static_assert(!HasOrder<UntaggedFigure>);
        static_assert(!HasEquality<UntaggedFigure>);

        // The type of the object is known here
        static_assert(HasOrder<UntaggedDisk>);
        static_assert(HasEquality<UntaggedDisk>);
        BOOST_TEST(!HasOrder<UntaggedFigure>);
    }

    // Without the list, the members of a base with a `Kind` are all there
    // is to compare, which two derived objects can share.
    void test_unlisted_base()
    {
        static_assert(!HasOrder<UnlistedMark>);
        static_assert(!HasEquality<UnlistedMark>);
        static_assert(HasOrder<ListedMark>);
        static_assert(HasEquality<ListedMark>);
        static_assert(HasOrder<ListedDot>);
        static_assert(HasEquality<ListedDot>);

        ListedDot a;
        ListedDot b;
        b.radius = 2;
        ListedMark const& left = a;
        ListedMark const& right = b;
        bool const same = left == right;
        BOOST_TEST(!same);
    }

    // The constraint looks at the description alone, so a member that
    // cannot be compared is an error in the body and not a rejection.
    void test_member_without_operators()
    {
        static_assert(!HasOrder<Handle>);
        static_assert(!HasEquality<Handle>);
        static_assert(CallsCompareMembers<Holder>);
        static_assert(CallsEqualMembers<Holder>);
        static_assert(HasOrder<Holder>);
        static_assert(HasEquality<Holder>);
        BOOST_TEST(HasOrder<Holder>);
    }

    // The compiler derives the other operators from `<=>` and `==`.
    void test_derived_operators()
    {
        DescribedPoint const a{ 1, 2 };
        DescribedPoint const b{ 1, 3 };
        // Compared outside `BOOST_TEST`, which calls the operators from a
        // namespace that does not see those of `mrdocs` for these types
        bool const less = a < b;
        bool const lessEqual = a <= b;
        bool const greater = b > a;
        bool const greaterEqual = b >= a;
        bool const different = a != b;
        bool const differentFromItself = a != a;
        BOOST_TEST(less);
        BOOST_TEST(lessEqual);
        BOOST_TEST(greater);
        BOOST_TEST(greaterEqual);
        BOOST_TEST(different);
        BOOST_TEST(!differentFromItself);
    }
};

// ------------------------------------------------------------------
// Location: no bases, no enum members.
// ------------------------------------------------------------------

struct LocationCompare
{
    void test_equal()
    {
        Location a("f", "s", "p", 10, 5, false);
        Location b("f", "s", "p", 10, 5, false);
        BOOST_TEST(std::is_eq(a <=> b));
        BOOST_TEST(a == b);
    }

    void test_less()
    {
        Location a("f", "s", "p", 10, 5, false);
        Location b("f", "s", "p", 20, 5, false);
        BOOST_TEST(std::is_lt(a <=> b));
        BOOST_TEST(!(a == b));
    }

    void test_greater()
    {
        Location a("f", "s", "p", 20, 5, false);
        Location b("f", "s", "p", 10, 5, false);
        BOOST_TEST(std::is_gt(a <=> b));
    }

    void test_first_member_wins()
    {
        // ShortPath is the first described member;
        // a difference there must outweigh any later member.
        Location a("f", "a", "z", 99, 99, true);
        Location b("f", "b", "a",  1,  1, false);
        BOOST_TEST(std::is_lt(a <=> b));
    }
};

// ------------------------------------------------------------------
// TArg / TypeTArg: has bases (TArgCommonBase<>->TArg), has enum
// member (TArg::Kind).
// ------------------------------------------------------------------

struct TArgCompare
{
    void test_equal()
    {
        TypeTArg a;
        TypeTArg b;
        BOOST_TEST(std::is_eq(a.asTArg() <=> b.asTArg()));
        BOOST_TEST(a.asTArg() == b.asTArg());
    }

    void test_enum_difference()
    {
        // Directly tweak Kind to exercise the enum comparison path.
        TypeTArg a;
        TypeTArg b;
        const_cast<TArgKind&>(b.asTArg().Kind) = TArgKind::Template;
        BOOST_TEST(std::is_neq(a.asTArg() <=> b.asTArg()));
    }

    void test_base_short_circuits()
    {
        TypeTArg a;
        TypeTArg b;
        // Make the base (TArg) differ so the member loop is skipped.
        const_cast<TArgKind&>(a.asTArg().Kind) = TArgKind::Constant;
        // Even though derived fields are equal, the base difference
        // must determine the result.
        BOOST_TEST(std::is_neq(a <=> b));
    }
};

// ------------------------------------------------------------------
// doc::HeadingBlock: has two bases (BlockCommonBase, InlineContainer)
// and an own unsigned member (level).
// ------------------------------------------------------------------

struct HeadingCompare
{
    void test_equal()
    {
        doc::HeadingBlock a;
        doc::HeadingBlock b;
        BOOST_TEST(std::is_eq(a <=> b));
        BOOST_TEST(a == b);
    }

    void test_level_difference()
    {
        doc::HeadingBlock a;
        doc::HeadingBlock b;
        a.level = 2;
        b.level = 4;
        BOOST_TEST(std::is_lt(a <=> b));
        BOOST_TEST(!(a == b));
    }
};

// ------------------------------------------------------------------
// Polymorphic<TArg>, Polymorphic<Name>, Polymorphic<Type>.
// ------------------------------------------------------------------

struct PolymorphicCompare
{
    void test_polymorphic_targ_equal()
    {
        Polymorphic<TArg> a{TypeTArg{}};
        Polymorphic<TArg> b{TypeTArg{}};
        BOOST_TEST(std::is_eq(a <=> b));
        BOOST_TEST(a == b);
    }

    void test_polymorphic_targ_not_equal()
    {
        Polymorphic<TArg> a{TypeTArg{}};
        Polymorphic<TArg> b{ConstantTArg{}};
        BOOST_TEST(!(a == b));
    }

    void test_polymorphic_name_equal()
    {
        Polymorphic<Name> a{IdentifierName{}};
        Polymorphic<Name> b{IdentifierName{}};
        BOOST_TEST(std::is_eq(a <=> b));
        BOOST_TEST(a == b);
    }

    void test_polymorphic_name_not_equal()
    {
        IdentifierName n1;
        n1.Identifier = "a";
        IdentifierName n2;
        n2.Identifier = "b";
        Polymorphic<Name> a{std::move(n1)};
        Polymorphic<Name> b{std::move(n2)};
        BOOST_TEST(!(a == b));
    }

    void test_polymorphic_type_equal()
    {
        Polymorphic<Type> a{NamedType{}};
        Polymorphic<Type> b{NamedType{}};
        BOOST_TEST(std::is_eq(a <=> b));
        BOOST_TEST(a == b);
    }

    void test_polymorphic_type_not_equal()
    {
        Polymorphic<Type> a{NamedType{}};
        Polymorphic<Type> b{PointerType{}};
        BOOST_TEST(!(a == b));
    }
};

/*  The comparisons of symbols, through the record, its base and `Polymorphic`.

    `Symbol` lists its derived classes, so its operators compare `Kind` and
    then call those of the derived class. `RecordSymbol` compares the members
    of its bases and its own. Code that stores a changed copy of a symbol
    relies on `==` to see the change.
*/
struct SymbolCompare
{
    SymbolID const id =
        SymbolID::createFromString("mrdocs-unit-test-widget");

    /*  Return a record named `widget` with the ID `id`.
    */
    RecordSymbol
    makeWidget() const
    {
        RecordSymbol widget(id);
        widget.Name = "widget";
        return widget;
    }

    /*  Check that two copies of a record are equal in every form, so the
        tests of a difference do not pass with an `==` that is always false.
    */
    void
    test_equal() const
    {
        RecordSymbol const widget = makeWidget();
        RecordSymbol const copy = widget;
        BOOST_TEST(copy == widget);
        BOOST_TEST(std::is_eq(copy <=> widget));

        BOOST_TEST(copy.asInfo() == widget.asInfo());
        BOOST_TEST(std::is_eq(copy.asInfo() <=> widget.asInfo()));

        Polymorphic<Symbol> const a(copy);
        Polymorphic<Symbol> const b(widget);
        BOOST_TEST(a == b);
        BOOST_TEST(std::is_eq(a <=> b));
    }

    /*  Check that records that differ only in `IsFinal` differ in every form.

        They have equal members of `Symbol`, so `compareMembers<Symbol>`
        and `equalMembers<Symbol>` find no difference, and only the
        members of the record tell them apart.
    */
    void
    test_final_differs() const
    {
        RecordSymbol const widget = makeWidget();
        RecordSymbol sealed = widget;
        sealed.IsFinal = true;
        BOOST_TEST(!(sealed == widget));
        BOOST_TEST(std::is_gt(sealed <=> widget));

        BOOST_TEST(!(sealed.asInfo() == widget.asInfo()));
        BOOST_TEST(std::is_gt(sealed.asInfo() <=> widget.asInfo()));

        Polymorphic<Symbol> const a(sealed);
        Polymorphic<Symbol> const b(widget);
        BOOST_TEST(!(a == b));
        BOOST_TEST(std::is_gt(a <=> b));

        BOOST_TEST(equalMembers<Symbol>(sealed, widget));
        BOOST_TEST(std::is_eq(compareMembers<Symbol>(sealed, widget)));
    }

    /*  Check that a change of the doc, of its brief alone too, is a difference.

        The brief is not one of the blocks of `Document`, so a comparison of
        the blocks alone would miss it.
    */
    void
    test_doc_differs() const
    {
        RecordSymbol const widget = makeWidget();
        RecordSymbol documented = widget;
        documented.doc.emplace();
        BOOST_TEST(!(documented == widget));

        RecordSymbol briefed = documented;
        briefed.doc->brief.emplace();
        BOOST_TEST(!(briefed == documented));
        BOOST_TEST(briefed.doc != documented.doc);
        BOOST_TEST(!(briefed.asInfo() == documented.asInfo()));
        BOOST_TEST(std::is_gt(briefed <=> documented));
        BOOST_TEST(std::is_lt(documented <=> briefed));
        BOOST_TEST(std::is_gt(briefed.asInfo() <=> documented.asInfo()));

        RecordSymbol flagged = documented;
        flagged.doc->IsSeeBelow = true;
        BOOST_TEST(!(flagged == documented));
        BOOST_TEST(std::is_gt(flagged <=> documented));
    }

    /*  Check that symbols of two kinds are ordered by `Kind`.

        The name of the namespace is after that of the record, and its kind
        is before, so the test tells the kind from the first member of
        `Symbol`. A comparison that visits one kind may not cast the other
        symbol to it.
    */
    void
    test_kinds_differ() const
    {
        static_assert(SymbolKind::Namespace < SymbolKind::Record);
        RecordSymbol const widget = makeWidget();
        NamespaceSymbol other(id);
        other.Name = "zoo";
        BOOST_TEST(!(other.asInfo() == widget.asInfo()));
        BOOST_TEST(std::is_lt(other.asInfo() <=> widget.asInfo()));

        Polymorphic<Symbol> const a(other);
        Polymorphic<Symbol> const b(widget);
        BOOST_TEST(!(a == b));
        BOOST_TEST(std::is_lt(a <=> b));
    }
};

// ------------------------------------------------------------------

struct CompareTest
{
    void run()
    {
        ConstraintCompare constraints;
        constraints.test_concept();
        constraints.test_members_functions();
        constraints.test_operators();
        constraints.test_untagged_base();
        constraints.test_unlisted_base();
        constraints.test_member_without_operators();
        constraints.test_derived_operators();

        LocationCompare loc;
        loc.test_equal();
        loc.test_less();
        loc.test_greater();
        loc.test_first_member_wins();

        TArgCompare targ;
        targ.test_equal();
        targ.test_enum_difference();
        targ.test_base_short_circuits();

        HeadingCompare heading;
        heading.test_equal();
        heading.test_level_difference();

        PolymorphicCompare poly;
        poly.test_polymorphic_targ_equal();
        poly.test_polymorphic_targ_not_equal();
        poly.test_polymorphic_name_equal();
        poly.test_polymorphic_name_not_equal();
        poly.test_polymorphic_type_equal();
        poly.test_polymorphic_type_not_equal();

        SymbolCompare symbols;
        symbols.test_equal();
        symbols.test_final_differs();
        symbols.test_doc_differs();
        symbols.test_kinds_differ();
    }
};

} // describe_compare_test

using describe_compare_test::CompareTest;

TEST_SUITE(
    CompareTest,
    "clang.mrdocs.Support.Describe.Compare");

} // mrdocs
