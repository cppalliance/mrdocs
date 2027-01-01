//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../TestProject.hpp"
#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <compare>
#include <string>
#include <utility>
#include <vector>

namespace mrdocs {

// Whether no code outside the hierarchy of `T` can copy, move or assign one
template <class T>
constexpr bool cannotBeSliced =
    !std::is_copy_constructible_v<T> &&
    !std::is_move_constructible_v<T> &&
    !std::is_copy_assignable_v<T> &&
    !std::is_move_assignable_v<T>;

struct SymbolTest
{
    // A copy of one of these alone would drop the members of the derived
    // object. The bases are covered by `tagged_hierarchy`
    void
    test_common_bases_are_not_copyable()
    {
        static_assert(
            cannotBeSliced<SymbolCommonBase<SymbolKind::Record>>);
        static_assert(cannotBeSliced<TypeCommonBase<TypeKind::Named>>);
        static_assert(cannotBeSliced<NameCommonBase<NameKind::Identifier>>);
        static_assert(cannotBeSliced<TArgCommonBase<TArgKind::Type>>);
        static_assert(cannotBeSliced<TParamCommonBase<TParamKind::Type>>);
        static_assert(cannotBeSliced<
            AttributeCommonBase<AttributeKind::Deprecated>>);
        static_assert(cannotBeSliced<
            doc::BlockCommonBase<doc::BlockKind::Paragraph>>);
        static_assert(cannotBeSliced<
            doc::InlineCommonBase<doc::InlineKind::Text>>);
    }

    // Every family answers for a class, without an object of it
    void
    test_kind_of_a_class()
    {
        static_assert(IdentifierName::isIdentifier());
        static_assert(!IdentifierName::isSpecialization());
        static_assert(SpecializationName::isSpecialization());
        static_assert(SpecializationName::kind_id == NameKind::Specialization);
        static_assert(NamedType::isNamed());
    }

    /*  Check that `compareForListing` is a strict weak order for every
        combination of the options, and where it puts the constructors.

        The members of `widget` are declared so that the order of the
        listing and the order of the source disagree. A comparison that
        mixes groups with a location can give three answers that contradict
        each other, which a sort does not accept.
    */
    void
    test_strict_weak_order() const
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-symbol-compare", {}, reporter);
        BOOST_TEST(files::writeFileText(
            files::appendPath(project.src.path(), "input.cpp"),
            "struct widget {\n"
            "    widget(widget&&);\n"
            "    widget();\n"
            "    widget(widget const&);\n"
            "    explicit widget(int);\n"
            "    widget(int, int);\n"
            "    ~widget();\n"
            "    widget& operator=(widget&&);\n"
            "    void alpha();\n"
            "    widget& operator=(widget const&);\n"
            "    widget& operator=(int);\n"
            "    operator bool() const;\n"
            "    bool operator==(widget const&) const;\n"
            "    bool operator<(widget const&) const;\n"
            "    void zeta();\n"
            "    bool operator==(long) const;\n"
            "    bool operator==(int) const;\n"
            "};\n")
                .has_value());
        Config& config = project.config;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        config.overloads = false;
        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        std::vector<Symbol const*> members;
        for (Symbol const& symbol: *corpus)
        {
            if (symbol.isFunction())
            {
                members.push_back(&symbol);
            }
        }
        BOOST_TEST(members.size() == 16);

        for (unsigned bits = 0; bits < 64; ++bits)
        {
            config.sortMembersCtors1St = bits & 1;
            config.sortMembersDtors1St = bits & 2;
            config.sortMembersAssignment1St = bits & 4;
            config.sortMembersConversionLast = bits & 8;
            config.sortMembersRelationalLast = bits & 16;
            config.sortMembersBy = bits & 32
                ? ConfigSchema::SortSymbolBy::Location
                : ConfigSchema::SortSymbolBy::Name;
            auto const less = [&](Symbol const& a, Symbol const& b)
            {
                return std::is_lt(compareForListing(a, b, config, *corpus));
            };
            auto const equivalent = [&](Symbol const* a, Symbol const* b)
            {
                return !less(*a, *b) && !less(*b, *a);
            };
            bool isStrictWeakOrder = true;
            for (Symbol const* a: members)
            {
                isStrictWeakOrder &= !less(*a, *a);
                for (Symbol const* b: members)
                {
                    isStrictWeakOrder &=
                        !(less(*a, *b) && less(*b, *a));
                    for (Symbol const* c: members)
                    {
                        if (less(*a, *b) && less(*b, *c))
                        {
                            isStrictWeakOrder &= less(*a, *c);
                        }
                        if (equivalent(a, b) && equivalent(b, c))
                        {
                            isStrictWeakOrder &= equivalent(a, c);
                        }
                    }
                }
            }
            BOOST_TEST(isStrictWeakOrder);
        }

        // The lines of the constructors in the order of the listing
        auto const constructorLines = [&]
        {
            std::vector<Symbol const*> sorted = members;
            std::ranges::sort(sorted,
                [&](Symbol const* a, Symbol const* b)
                {
                    return std::is_lt(
                        compareForListing(*a, *b, config, *corpus));
                });
            std::vector<int> lines;
            for (Symbol const* symbol: sorted)
            {
                if (symbol->asFunction().FuncClass ==
                    FunctionClass::Constructor)
                {
                    lines.push_back(static_cast<int>(
                        getPrimaryLocation(*symbol)->LineNumber));
                }
            }
            return lines;
        };
        for (bool const ctorsFirst: {true, false})
        {
            config.sortMembersCtors1St = ctorsFirst;
            config.sortMembersBy = ConfigSchema::SortSymbolBy::Location;
            BOOST_TEST((constructorLines() == std::vector<int>{2, 3, 4, 5, 6}));
            // Fewer parameters first, then by type, `const&` before `&&`
            config.sortMembersBy = ConfigSchema::SortSymbolBy::Name;
            BOOST_TEST((constructorLines() == std::vector<int>{3, 5, 4, 2, 6}));
        }

        // `==(int)` is before `==(long)`, which is declared above it, and
        // the option puts both after `zeta`
        config.sortMembersRelationalLast = true;
        std::vector<Symbol const*> sorted = members;
        std::ranges::sort(sorted, [&](Symbol const* a, Symbol const* b)
        {
            return std::is_lt(compareForListing(*a, *b, config, *corpus));
        });
        auto const positionOfLine = [&](unsigned const line)
        {
            return std::ranges::find(sorted, line, [](Symbol const* symbol)
            {
                return getPrimaryLocation(*symbol)->LineNumber;
            });
        };
        BOOST_TEST(positionOfLine(15) < positionOfLine(17));
        BOOST_TEST(positionOfLine(17) < positionOfLine(16));
    }

    /*  A list with members of records and of namespaces has one order, when each has an option of its own.
    */
    void
    test_order_of_mixed_parents()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-symbol-mixed-parents", {}, reporter);
        BOOST_TEST(files::writeFileText(
            files::appendPath(project.src.path(), "input.cpp"),
            "struct base {};\n"
            "struct z : base {};\n"
            "struct outer { struct n : base {}; struct m : base {}; };\n"
            "struct b : base {};\n")
                .has_value());
        Config& config = project.config;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        config.sortMembersBy = ConfigSchema::SortSymbolBy::Name;
        config.sortNamespaceMembersBy = ConfigSchema::SortSymbolBy::Location;
        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        Expected<Symbol const&> base = std::as_const(*corpus).lookup("base");
        BOOST_TEST(base.has_value());
        MRDOCS_CHECK_OR(base);
        std::string names;
        for (SymbolID const& derivedId : base->asRecord().Derived)
        {
            names += corpus->get(derivedId).Name;
        }
        BOOST_TEST_EQ(names, "zbmn");
    }

    void
    run()
    {
        test_common_bases_are_not_copyable();
        test_kind_of_a_class();
        test_strict_weak_order();
        test_order_of_mixed_parents();
    }
};

TEST_SUITE(SymbolTest, "clang.mrdocs.Metadata.Symbol");

} // mrdocs
