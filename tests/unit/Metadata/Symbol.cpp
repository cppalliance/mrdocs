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
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Describe/Compare.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <compare>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace mrdocs {
namespace {

// Whether no code outside the hierarchy of `T` can copy, move or assign one
template <class T>
constexpr bool cannotBeSliced =
    !std::is_copy_constructible_v<T> &&
    !std::is_move_constructible_v<T> &&
    !std::is_copy_assignable_v<T> &&
    !std::is_move_assignable_v<T>;

struct SymbolTest
{
    SymbolID const id =
        SymbolID::createFromString("mrdocs-unit-test-widget");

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

    void
    test_name_with_template_arguments()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class T = void> struct box {};\n"
            "template <> struct box<int> {};\n"
            "template <> struct box<> {};\n"
            "template <class... T> struct list {};\n"
            "template <> struct list<> {};\n"
            "template <class T, class U> void f(T, U);\n"
            "template <> void f<int, char>(int, char);\n");
        std::vector<std::string> names;
        for (Symbol const& symbol: corpus)
        {
            if (symbol.isRecord() || symbol.isFunction())
            {
                names.push_back(nameWithTemplateArguments(symbol));
            }
        }
        std::ranges::sort(names);
        BOOST_TEST((names == std::vector<std::string>{
            "box", "box<>", "box<int>", "f", "f<int, char>", "list",
            "list<>"}));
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

    void
    test_generated_symbols()
    {
        static_assert(mightGenerate(ExtractionMode::Regular));
        static_assert(mightGenerate(ExtractionMode::SeeBelow));
        static_assert(!mightGenerate(ExtractionMode::Dependency));
        static_assert(!mightGenerate(ExtractionMode::ImplementationDefined));

        Config config;
        config.showEnumConstants = true;
        config.showNamespaces = true;
        EnumConstantSymbol red(SymbolID::createFromString("color::red"));
        NamespaceSymbol v1(SymbolID::createFromString("lib::v1"));
        v1.IsInline = true;
        red.Extraction = ExtractionMode::Regular;
        v1.Extraction = ExtractionMode::SeeBelow;
        BOOST_TEST(mightGenerate(red));
        BOOST_TEST(shouldGenerate(red, config));
        BOOST_TEST(shouldGenerate(v1, config));

        // The options hide symbols that might have a page
        config.showEnumConstants = false;
        BOOST_TEST(mightGenerate(red));
        BOOST_TEST(!shouldGenerate(red, config));
        BOOST_TEST(shouldGenerate(v1, config));
        config.showNamespaces = false;
        BOOST_TEST(!shouldGenerate(v1, config));

        // No option gives a dependency a page
        RecordSymbol dependency(SymbolID::createFromString("lib::dep"));
        dependency.Extraction = ExtractionMode::Regular;
        BOOST_TEST(shouldGenerate(dependency, config));
        dependency.Extraction = ExtractionMode::Dependency;
        BOOST_TEST(!mightGenerate(dependency));
        BOOST_TEST(!shouldGenerate(dependency, config));
    }

    // The object of a base has the members of the derived class
    void
    test_object_of_a_base()
    {
        RecordSymbol record(SymbolID::createFromString("lib::circle"));
        record.Name = "circle";
        record.IsFinal = true;
        Symbol const& base = record;
        dom::Value const object = dom::valueFrom(base);
        BOOST_TEST(object.isObject());
        MRDOCS_CHECK_OR(object.isObject());
        BOOST_TEST(object.get("name").getString() == "circle");
        BOOST_TEST(object.get("kind").getString() == "record");
        BOOST_TEST(object.get("isFinal").getBool());
    }

    void
    test_derived_symbols_are_assignable()
    {
        RecordSymbol target(SymbolID::global);
        RecordSymbol source(SymbolID::global);
        source.Name = "widget";
        source.IsFinal = true;
        target = std::as_const(source);
        BOOST_TEST(target.Name == "widget");
        BOOST_TEST(target.IsFinal);
    }

    /*  Check that records that differ only in `IsFinal` tie in a listing.

        A listing reads the members of `Symbol` alone for what it does not
        name.
    */
    void
    test_listing_ties() const
    {
        RecordSymbol widget(id);
        widget.Name = "widget";
        RecordSymbol sealed(id);
        sealed.Name = "widget";
        sealed.IsFinal = true;
        BOOST_TEST(std::is_eq(compareForListing(sealed, widget)));
    }

    /*  Return the type a source names `text`.
    */
    static Polymorphic<Type>
    namedType(std::string_view const text)
    {
        IdentifierName name;
        name.Identifier = text;
        NamedType type;
        type.Name = Polymorphic<Name>(std::move(name));
        return Polymorphic<Type>(std::move(type));
    }

    /*  Check that a listing puts `void f(int)` before `int f(int, int)`.

        `int` is before `void`, so the test tells the number of parameters
        from the return type, which is the first described member of a
        function.
    */
    void
    test_listing_functions() const
    {
        FunctionSymbol one(id);
        one.Name = "f";
        one.ReturnType = namedType("void");
        one.Params.resize(1);
        one.Params[0].Type = namedType("int");

        FunctionSymbol two(id);
        two.Name = "f";
        two.ReturnType = namedType("int");
        two.Params.resize(2);
        two.Params[0].Type = namedType("int");
        two.Params[1].Type = namedType("int");

        BOOST_TEST(std::is_gt(one.ReturnType <=> two.ReturnType));
        BOOST_TEST(std::is_lt(compareForListing(one, two)));
        BOOST_TEST(std::is_gt(compareForListing(two, one)));
    }

    /*  Check that a listing puts `void f(int)` before a `void f(int, int)` declared above it.

        The two overloads differ in their line and their parameters only.
        `compareMembers` reads `Loc`, a member of `Symbol`, before `Params`,
        so it puts the overload with two parameters first.
    */
    void
    test_listing_ignores_source_order() const
    {
        FunctionSymbol two(id);
        two.Name = "f";
        two.Loc.Loc.emplace_back("f.hpp", "f.hpp", "f.hpp", 1, 6, false);
        two.ReturnType = namedType("void");
        two.Params.resize(2);
        two.Params[0].Type = namedType("int");
        two.Params[1].Type = namedType("int");

        FunctionSymbol one(id);
        one.Name = "f";
        one.Loc.Loc.emplace_back("f.hpp", "f.hpp", "f.hpp", 2, 6, false);
        one.ReturnType = namedType("void");
        one.Params.resize(1);
        one.Params[0].Type = namedType("int");

        BOOST_TEST(std::is_lt(compareForListing(one, two)));
        BOOST_TEST(std::is_gt(compareForListing(two, one)));
        BOOST_TEST(std::is_gt(compareMembers<FunctionSymbol>(one, two)));
        BOOST_TEST(std::is_lt(compareMembers<FunctionSymbol>(two, one)));
    }

    /*  Check that a listing puts `void f(int)` before a `void f(int, int)` with an earlier anchor.

        The anchors are those of a finished corpus, where a suffix from the
        hash of the ID tells two overloads apart. `compareMembers` reads
        `Anchor` before `Loc` and `Params`, so it puts the overload with two
        parameters first, an order that means nothing to a reader.
    */
    void
    test_listing_ignores_anchors() const
    {
        FunctionSymbol one(id);
        one.Name = "f";
        one.Anchor = "f-0c";
        one.Loc.Loc.emplace_back("f.hpp", "f.hpp", "f.hpp", 1, 6, false);
        one.ReturnType = namedType("void");
        one.Params.resize(1);
        one.Params[0].Type = namedType("int");

        FunctionSymbol two(id);
        two.Name = "f";
        two.Anchor = "f-0a";
        two.Loc.Loc.emplace_back("f.hpp", "f.hpp", "f.hpp", 2, 6, false);
        two.ReturnType = namedType("void");
        two.Params.resize(2);
        two.Params[0].Type = namedType("int");
        two.Params[1].Type = namedType("int");

        BOOST_TEST(std::is_lt(compareForListing(one, two)));
        BOOST_TEST(std::is_gt(compareForListing(two, one)));
        BOOST_TEST(std::is_gt(compareMembers<FunctionSymbol>(one, two)));
        BOOST_TEST(std::is_lt(compareMembers<FunctionSymbol>(two, one)));
    }

    /*  Check that a listing orders guides by what they deduce before the number of parameters.

        `box(int, int) -> A` is before `box(int) -> B`, although it takes
        more parameters. For every other kind that takes parameters, their
        number is the criterion after the name.
    */
    void
    test_listing_guides() const
    {
        GuideSymbol toA(id);
        toA.Name = "box";
        toA.Deduced = namedType("A");
        toA.Params.resize(2);
        toA.Params[0].Type = namedType("int");
        toA.Params[1].Type = namedType("int");

        GuideSymbol toB(id);
        toB.Name = "box";
        toB.Deduced = namedType("B");
        toB.Params.resize(1);
        toB.Params[0].Type = namedType("int");

        BOOST_TEST(std::is_lt(compareForListing(toA, toB)));
        BOOST_TEST(std::is_gt(compareForListing(toB, toA)));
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
        config.useCppreferenceTagfile = false;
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
        config.useCppreferenceTagfile = false;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        config.sortMembersBy = ConfigSchema::SortSymbolBy::Name;
        config.sortNamespaceMembersBy = ConfigSchema::SortSymbolBy::Location;
        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        Expected<Symbol const&> base = corpus->lookup("base");
        BOOST_TEST(base.has_value());
        MRDOCS_CHECK_OR(base);
        std::string names;
        for (SymbolID const& derivedId : base->asRecord().Derived)
        {
            names += corpus->get(derivedId)->Name;
        }
        BOOST_TEST_EQ(names, "zbmn");
    }

    void
    run()
    {
        test_common_bases_are_not_copyable();
        test_order_of_mixed_parents();
        test_name_with_template_arguments();
        test_kind_of_a_class();
        test_generated_symbols();
        test_object_of_a_base();
        test_derived_symbols_are_assignable();
        test_listing_ties();
        test_listing_functions();
        test_listing_ignores_source_order();
        test_listing_ignores_anchors();
        test_listing_guides();
        test_strict_weak_order();
    }
};

} // (anon)

TEST_SUITE(SymbolTest, "clang.mrdocs.Metadata.Symbol");

} // mrdocs
