//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../TestProject.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <test_suite/test_suite.hpp>
#include <cstddef>
#include <string>
#include <string_view>

namespace mrdocs {

/*  The unit tests of `NamespacesFinalizer`. */
struct NamespacesFinalizerTest
{
    /*  Return the corpus a build leaves for `source`, or the error that stopped it.

        The option `inline-namespace-members` is set to `mode`.

        The bundled cppreference tagfile is off.
    */
    static Expected<Corpus>
    build(
        report::Reporter& reporter,
        std::string_view const source,
        ConfigSchema::InlineNamespaceMembers const mode)
    {
        TestProject project =
            makeTestProject("mrdocs-namespaces-finalizer", {}, reporter);
        BOOST_TEST(files::writeFileText(
            files::appendPath(project.src.path(), "input.cpp"), source)
                .has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        config.inlineNamespaceMembers = mode;
        return Corpus::build(config, reporter);
    }

    /*  An empty, undocumented namespace is removed, and its inline namespace goes with it.

        This holds in every `inline-namespace-members` setting.
    */
    void
    testEmptyInlineNamespaceOfRemovedNamespace()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        for (Mode const mode : {Mode::Move, Mode::Keep, Mode::Copy})
        {
            report::Reporter reporter;
            reporter.setMinimumLevel(report::Level::fatal);
            Expected<Corpus> corpus = build(reporter,
                "namespace lib { inline namespace v3 {} }\n", mode);
            BOOST_TEST(corpus.has_value());
            MRDOCS_CHECK_OR(corpus);
            BOOST_TEST(corpus->empty());
            BOOST_TEST(!corpus->lookup(SymbolID::global, "lib").has_value());
            BOOST_TEST(!corpus->lookup(SymbolID::global, "lib::v3")
                .has_value());
        }
    }

    /*  With `Move`, a member of `v2` is in `lib` unless a program cannot name it there.

        Each case declares `x` in `lib::v2` and in `lib`. The names it has
        in `lib` are counted, and the one that `lib` declares always stays.
    */
    void
    testConflictingMembers()
    {
        struct Case
        {
            std::string_view inlineMember;
            std::string_view member;
            std::size_t count;
        };
        static constexpr Case cases[] = {
            {"void x(int);", "void x(int);", 1},
            {"int x(int);", "void x(int);", 1},
            {"void x(int);", "void x(char*);", 2},
            {"template <class T> void x(T);", "void x(int);", 2},
            {"struct x {};", "struct x {};", 1},
            {"struct x;", "struct x {};", 1},
            {"struct x { struct y { int z; }; };", "void x(int);", 1},
            {"enum x { a };", "enum x { b };", 1},
            {"using x = int;", "using x = int;", 1},
            {"using x = int;", "using x = long;", 1},
            {"extern int x;", "extern int x;", 1},
            {"extern \"C\" void x();", "extern \"C\" void x();", 1},
            {"using o::x;", "using o::x;", 2},
            {"namespace x = o;", "namespace x = o;", 1},
            {"struct x {};", "using x = v2::x;", 2},
            {"enum x { a };", "using x = v2::x;", 2},
            {"struct x {};", "using x = v2::x const;", 1},
            {"struct x { friend void y(x) {} };", "struct x {};", 1},
            {"struct x { struct z { friend void y(z) {} }; };",
             "struct x {};", 1},
            {"namespace x { void y(); }", "namespace x = v2::x;", 2},
            {"using x = I;", "using x = int;", 1},
            {"namespace x = self;", "namespace x = o;", 1},
            {"void x(Self);", "void x(int);", 1},
            {"void x(Self);", "void x(char*);", 2},
            {"struct y { friend void x(int); };", "void x(int);", 2},
            {"void x(I const*);", "void x(int const*);", 1},
            {"void x(void (*)(I));", "void x(void (*)(int));", 1},
            {"void x(I (*)[3]);", "void x(int (*)[3]);", 1},
            {"void x(int (c::*)(I));", "void x(int (c::*)(int));", 1},
            {"void x(box<I>);", "void x(box<int>);", 1},
            {"void x(box<I>);", "void x(box<char>);", 2},
            {"void x(box<I>::in*);", "void x(box<int>::in*);", 1},
            {"void x(P<int>);", "void x(int*);", 1},
            {"void x(P<P<I> const>);", "void x(int* const*);", 1},
            {"void x(P<int>);", "void x(char*);", 2},
            {"void x(R const);", "void x(int&);", 1},
            {"void x(A const&);", "void x(int const(&)[2]);", 1},
            {"void x(V<c>);", "void x(char*);", 2},
            {"template <I N> void x();", "template <int N> void x();", 1},
            {"template <class T> void x(T) requires (sizeof(T) == 1);",
             "template <class T> void x(T) requires (sizeof(T) == 2);", 2},
            {"template <class T> typename T::a x(T);",
             "template <class T> typename T::b x(T);", 2}};
        for (Case const& c : cases)
        {
            report::Reporter reporter;
            reporter.setMinimumLevel(report::Level::fatal);
            std::string const source = std::string(
                "namespace o { struct x {}; }\n"
                "namespace self = o;\n"
                "namespace self = self;\n"
                "typedef int Self;\n"
                "typedef Self Self;\n"
                "namespace lib {\n"
                "using I = int;\n"
                "using R = int&;\n"
                "using A = int[2];\n"
                "template <class T> using P = T*;\n"
                "template <class T> using V = typename T::type;\n"
                "template <class T> struct box { struct in; };\n"
                "struct c { using type = int; };\n"
                "inline namespace v2 { ")
                    + std::string(c.inlineMember) + " }\n"
                    + std::string(c.member) + "\n}\n";
            Expected<Corpus> corpus = build(
                reporter, source, ConfigSchema::InlineNamespaceMembers::Move);
            BOOST_TEST(corpus.has_value());
            MRDOCS_CHECK_OR_CONTINUE(corpus);
            Expected<Symbol const&> lib =
                corpus->lookup(SymbolID::global, "lib");
            BOOST_TEST(lib.has_value());
            MRDOCS_CHECK_OR_CONTINUE(lib);
            std::size_t count = 0;
            for (SymbolID const& id : allMembers(lib->asNamespace()))
            {
                Optional<Symbol const&> member = corpus->get(id);
                BOOST_TEST(member.has_value());
                MRDOCS_CHECK_OR_CONTINUE(member);
                MRDOCS_CHECK_OR_CONTINUE(member->Name == "x");
                BOOST_TEST(member->Parent == lib->id);
                // The overload set is one member that stands for its functions
                count += member->isOverloads()
                    ? member->asOverloads().Members.size() : 1;
            }
            BOOST_TEST_EQ(count, c.count);
        }
    }

    /*  An alias that two inline namespaces and `lib` declare stays once, and the names of it link to that one.

        The alias of `lib` has no comment, so it gets the one of `v2`.
    */
    void
    testRepeatedAlias()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> corpus = build(reporter,
            "namespace a { struct S {}; }\n"
            "namespace lib {\n"
            "inline namespace v2 {\n"
            "/// A number.\n"
            "using T = int;\n"
            "namespace x = ::a;\n"
            "inline namespace abi { using T = int; void g(T); }\n"
            "void f(T const*, x::S);\n"
            "}\n"
            "using T = int;\n"
            "namespace x = ::a;\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Move);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        Expected<Symbol const&> lib = corpus->lookup("lib");
        Expected<Symbol const&> T = corpus->lookup("lib::T");
        Expected<Symbol const&> f = corpus->lookup("lib::f");
        Expected<Symbol const&> g = corpus->lookup("lib::g");
        BOOST_TEST((lib && T && f && g));
        MRDOCS_CHECK_OR(lib && T && f && g);
        NamespaceTranche const& members = lib->asNamespace().Members;
        BOOST_TEST_EQ(members.Typedefs.size(), 1u);
        BOOST_TEST_EQ(members.NamespaceAliases.size(), 1u);
        BOOST_TEST(T->doc.has_value());
        Optional<Location> const location = getPrimaryLocation(*T);
        BOOST_TEST((location && location->LineNumber == 10u));
        std::vector<Param> const& params = f->asFunction().Params;
        BOOST_TEST(
            params[0].Type->asPointer().PointeeType->namedSymbol() == T->id);
        Name const& s = *params[1].Type->asNamed().Name;
        BOOST_TEST(s.Prefix.has_value());
        MRDOCS_CHECK_OR(s.Prefix);
        BOOST_TEST((*s.Prefix)->id == members.NamespaceAliases.front());
        BOOST_TEST(
            g->asFunction().Params[0].Type->namedSymbol() == T->id);
    }

    /*  A conflict removes a namespace alias from its own namespace only.

        `lib::v2::x` and `other::x` are aliases of one namespace.
    */
    void
    testConflictingNamespaceAlias()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> corpus = build(reporter,
            "namespace a { void f(); }\n"
            "namespace b { void g(); }\n"
            "namespace lib {\n"
            "inline namespace v2 { namespace x = ::a; }\n"
            "namespace x = ::b;\n"
            "}\n"
            "namespace other { namespace x = ::a; }\n",
            ConfigSchema::InlineNamespaceMembers::Move);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        BOOST_TEST(corpus->lookup("lib::x::g").has_value());
        BOOST_TEST(corpus->lookup("other::x::f").has_value());
        Expected<Symbol const&> const a = corpus->lookup("a");
        Expected<Symbol const&> const b = corpus->lookup("b");
        Expected<Symbol const&> const inLib = corpus->lookup("lib::x");
        Expected<Symbol const&> const inOther = corpus->lookup("other::x");
        BOOST_TEST((a && b && inLib && inOther));
        MRDOCS_CHECK_OR(a && b && inLib && inOther);
        BOOST_TEST(inLib->asNamespaceAlias().AliasedSymbol.id == b->id);
        BOOST_TEST(inOther->asNamespaceAlias().AliasedSymbol.id == a->id);
        Expected<Symbol const&> lib = corpus->lookup("lib");
        BOOST_TEST(lib.has_value());
        MRDOCS_CHECK_OR(lib);
        BOOST_TEST_EQ(lib->asNamespace().Members.NamespaceAliases.size(), 1u);
    }

    /*  Two inline namespaces that declare the same function both lose it.
    */
    void
    testConflictingInlineNamespaces()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> corpus = build(reporter,
            "namespace lib {\n"
            "inline namespace a { void f(); void only_a(); }\n"
            "inline namespace b { void f(); void only_b(); }\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Move);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        BOOST_TEST(!corpus->lookup(SymbolID::global, "lib::f").has_value());
        BOOST_TEST(corpus->lookup(SymbolID::global, "lib::only_a").has_value());
        BOOST_TEST(corpus->lookup(SymbolID::global, "lib::only_b").has_value());
    }

    /*  A namespace of an inline namespace and its opening outside it are one namespace.

        `twice` is declared in both, and is one function. So is `outside`,
        which has its definition outside both. With `Move`, the name
        `lib::v2::detail` names nothing.
    */
    void
    testReopenedNamespace()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        for (Mode const mode : {Mode::Move, Mode::Keep, Mode::Copy})
        {
            report::Reporter reporter;
            reporter.setMinimumLevel(report::Level::fatal);
            Expected<Corpus> corpus = build(reporter,
                "namespace lib {\n"
                "inline namespace v2 {\n"
                "namespace detail { void f(); void twice(); }\n"
                "}\n"
                "namespace detail { void g(); void twice() {} void outside(); }\n"
                "}\n"
                "void lib::detail::outside() {}\n", mode);
            BOOST_TEST(corpus.has_value());
            MRDOCS_CHECK_OR(corpus);
            for (std::string const name : {"f", "g", "twice", "outside"})
            {
                Expected<Symbol const&> direct = corpus->lookup(
                    SymbolID::global, "lib::detail::" + name);
                Expected<Symbol const&> full = corpus->lookup(
                    SymbolID::global, "lib::v2::detail::" + name);
                BOOST_TEST(direct.has_value());
                BOOST_TEST(full.has_value() == (mode != Mode::Move));
                MRDOCS_CHECK_OR_CONTINUE(direct && full);
                BOOST_TEST(direct->id == full->id);
            }
            Expected<Symbol const&> detail =
                corpus->lookup(SymbolID::global, "lib::detail");
            BOOST_TEST(detail.has_value());
            MRDOCS_CHECK_OR(detail);
            BOOST_TEST_EQ(detail->asNamespace().Members.Functions.size(), 4u);
        }
    }

    /*  A removed namespace takes the inline namespace inside it with it.

        The members of `deep` moved to `detail` before `detail` is removed.
    */
    void
    testInlineNamespaceOfConflict()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> corpus = build(reporter,
            "namespace lib {\n"
            "namespace detail { void a(); }\n"
            "inline namespace v2 { namespace detail {\n"
            "inline namespace deep { void f(); }\n"
            "} }\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Move);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        for (Symbol const& symbol : *corpus)
        {
            BOOST_TEST(symbol.Name != "deep");
            BOOST_TEST(symbol.Name != "f");
        }
        BOOST_TEST(
            corpus->lookup(SymbolID::global, "lib::detail::a").has_value());
    }

    /*  The function of a using-declaration stays when the class with the declaration is removed.
    */
    void
    testUsingDeclarationOfConflict()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> corpus = build(reporter,
            "struct base { void f(); };\n"
            "namespace lib {\n"
            "inline namespace v2 {\n"
            "struct x : base { using base::f; void g(); };\n"
            "}\n"
            "struct x {};\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Move);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        BOOST_TEST(corpus->lookup("base::f").has_value());
        for (Symbol const& symbol : *corpus)
        {
            BOOST_TEST(symbol.Name != "g");
        }
    }

    /*  The function that `lib` declares is the one that `lib::draw` names in every setting.

        `v2` declares the same function, and before it, in the source.
    */
    void
    testMemberOfScopeFirst()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        for (Mode const mode : {Mode::Move, Mode::Keep, Mode::Copy})
        {
            report::Reporter reporter;
            reporter.setMinimumLevel(report::Level::fatal);
            Expected<Corpus> corpus = build(reporter,
                "namespace lib {\n"
                "inline namespace v2 { void draw(int); }\n"
                "void draw(int);\n"
                "}\n", mode);
            BOOST_TEST(corpus.has_value());
            MRDOCS_CHECK_OR(corpus);
            Expected<Symbol const&> draw =
                corpus->lookup(SymbolID::global, "lib::draw");
            BOOST_TEST(draw.has_value());
            MRDOCS_CHECK_OR(draw);
            Optional<Location> const location = getPrimaryLocation(*draw);
            BOOST_TEST(location.has_value());
            MRDOCS_CHECK_OR(location);
            BOOST_TEST_EQ(location->LineNumber, 3u);
        }
    }

    /*  A member of nested inline namespaces is found from `lib` in every setting.

        With `Move`, the inline namespaces are not in the corpus, and only
        `lib::f` names the function.
    */
    void
    testNestedInlineNamespace()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        for (Mode const mode : {Mode::Move, Mode::Keep, Mode::Copy})
        {
            report::Reporter reporter;
            reporter.setMinimumLevel(report::Level::fatal);
            Expected<Corpus> corpus = build(reporter,
                "namespace lib { inline namespace v2 {\n"
                "inline namespace abi { void f(); }\n"
                "} }\n", mode);
            BOOST_TEST(corpus.has_value());
            MRDOCS_CHECK_OR(corpus);
            BOOST_TEST(corpus->lookup("lib::f").has_value());
            for (std::string_view const name :
                {"lib::abi::f", "lib::v2::f", "lib::v2::abi::f", "lib::v2"})
            {
                BOOST_TEST(corpus->lookup(name).has_value() ==
                    (mode != Mode::Move));
            }
        }
    }

    /*  With `Move`, a declaration that names the inline namespace names no symbol.
    */
    void
    testReferencesToMovedNamespace()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> corpus = build(reporter,
            "namespace lib {\n"
            "/// The second version.\n"
            "inline namespace v2 { void f(); }\n"
            "using namespace v2;\n"
            "namespace current = v2;\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Move);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        for (Symbol const& symbol : *corpus)
        {
            BOOST_TEST(symbol.Name != "v2");
        }
        BOOST_TEST(corpus->lookup("lib::f").has_value());
        Expected<Symbol const&> const current = corpus->lookup("lib::current");
        BOOST_TEST(current.has_value());
        MRDOCS_CHECK_OR(current);
        BOOST_TEST(
            current->asNamespaceAlias().AliasedSymbol.id == SymbolID::invalid);
    }

    /*  Run the tests of the suite.
    */
    void
    run()
    {
        testEmptyInlineNamespaceOfRemovedNamespace();
        testConflictingMembers();
        testRepeatedAlias();
        testConflictingNamespaceAlias();
        testConflictingInlineNamespaces();
        testReopenedNamespace();
        testInlineNamespaceOfConflict();
        testUsingDeclarationOfConflict();
        testMemberOfScopeFirst();
        testNestedInlineNamespace();
        testReferencesToMovedNamespace();
    }
};

TEST_SUITE(
    NamespacesFinalizerTest,
    "clang.mrdocs.Metadata.Finalizers.NamespacesFinalizer");

} // mrdocs
