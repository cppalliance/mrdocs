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
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <mrdocs/detail/Corpus/Lookup.hpp>
#include <mrdocs/detail/Corpus/UnionLookupOperations.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs {

using detail::ParsedRef;
using detail::ParsedRefComponent;

static_assert(detail::LookupSource<detail::CorpusLookupOperations>);
static_assert(detail::LookupSource<detail::tagfile::TagfileIndex>);
static_assert(detail::LookupSource<detail::UnionLookupOperations>);
static_assert(!detail::LookupSource<Corpus>);
static_assert(!detail::LookupSource<detail::NameIndex>);

namespace {

/*  Return true when a member can match a component by name.

    This is the plain reading of the rule the scope index follows: true
    when `member.Name` equals `component.Name`, and otherwise only for a
    function or an overload set, when the component is an operator such as
    `operator+` and the member has the same overloaded operator, or when
    the component is a conversion and the member is a conversion function.
    Every other member matches by `Name` only.

    @param member The member tested against the component.
    @param component The component with the name, operator or conversion the
    member is tested against.
    @return Whether the member can match the component by name.
*/
bool
canMatchByName(Symbol const& member, ParsedRefComponent const& component)
{
    if (member.Name == component.Name)
    {
        return true;
    }
    return visit(member, [&]<typename MInfoTy>(MInfoTy const& M) -> bool
    {
        if constexpr (
            std::same_as<MInfoTy, FunctionSymbol> ||
            std::same_as<MInfoTy, OverloadsSymbol>)
        {
            if (component.isOperator())
            {
                return M.OverloadedOperator == component.Operator;
            }
            if (component.isConversion())
            {
                return M.FuncClass == FunctionClass::Conversion;
            }
        }
        return false;
    });
}

/*  Append one level of members of `scope`, then the functions of the
    overload sets among them, to `out`.

    For a class `C` with a member `x` and an overload set `f` holding
    `f(int)` and `f(char)`, it appends `x`, `f`, `f(int)`, `f(char)`: the
    members of an overload set come after all the direct members.
    `moved` lists the inline namespaces of `scope` with members that live in it,
    which no member list of `scope` has. They come after the direct members,
    and the members of the overload sets among them come last.

    This is the order in which `NameIndex::insert` places them, so a walk of
    the members and a read of the table of the scope can be compared.

    @param corpus The corpus the members belong to.
    @param scope The scope to append the members of.
    @param out Receives the IDs of the members.
    @param moved The inline namespaces of `scope` with members that live in it.
*/
void
appendMembersAndOverloadFunctions(
    Corpus const& corpus,
    Symbol const& scope,
    std::vector<SymbolID>& out,
    std::span<SymbolID const> moved = {})
{
    auto pushAllMembersOf = [&](Symbol const& I)
    {
        visit(I, [&]<typename CInfoTy>(CInfoTy const& C) -> Symbol const*
        {
            if constexpr (SymbolParent<CInfoTy>)
            {
                for (SymbolID const& MId : allMembers(C))
                {
                    out.push_back(MId);
                }
            }
            return nullptr;
        });
    };
    std::size_t const first = out.size();
    pushAllMembersOf(scope);
    // An inline namespace with members moved to this scope is no
    // member of it, but a reference can still name the namespace, so the
    // lookup finds it as if it were.
    out.insert(out.end(), moved.begin(), moved.end());
    std::size_t const rootMembersEnd = out.size();
    for (std::size_t i = first; i < rootMembersEnd; ++i)
    {
        SymbolID const id = out[i];
        Optional<Symbol const&> I = corpus.get(id);
        MRDOCS_CHECK_OR_CONTINUE(I);
        MRDOCS_CHECK_OR_CONTINUE(I->isOverloads());
        pushAllMembersOf(*I);
    }
}

/*  Append the candidates of a component by testing every member in order.

    It is the plain reading that the index's tables are checked against.

    @return false when the scope has no members at all
*/
bool
scanCandidates(
    Corpus const& corpus,
    Symbol const& scope,
    ParsedRefComponent const& component,
    llvm::SmallVectorImpl<SymbolID>& out)
{
    std::vector<SymbolID> memberIDs;
    appendMembersAndOverloadFunctions(corpus, scope, memberIDs);
    MRDOCS_CHECK_OR(!memberIDs.empty(), false);
    for (SymbolID const& memberID : memberIDs)
    {
        Optional<Symbol const&> memberPtr = corpus.get(memberID);
        MRDOCS_CHECK_OR_CONTINUE(memberPtr);
        if (canMatchByName(*memberPtr, component))
        {
            out.push_back(memberID);
        }
    }
    return true;
}

/*  Append the transparent members of a scope by testing every member.

    It is the plain reading that the index's table is checked against.
*/
void
scanTransparentMembers(
    Corpus const& corpus,
    Symbol const& scope,
    llvm::SmallVectorImpl<SymbolID>& out)
{
    std::vector<SymbolID> memberIDs;
    appendMembersAndOverloadFunctions(corpus, scope, memberIDs);
    for (SymbolID const& memberID : memberIDs)
    {
        Optional<Symbol const&> memberPtr = corpus.get(memberID);
        MRDOCS_CHECK_OR_CONTINUE(memberPtr);
        MRDOCS_CHECK_OR_CONTINUE(isTransparent(*memberPtr));
        out.push_back(memberID);
    }
}


} // (anon)

/*  The unit tests of the name lookup over a corpus. */
struct LookupTest
{
    /*  The input the tests of the member names use: a namespace `lib` with
        a struct `box` that declares `operator==`, the conversions
        `operator bool` and `operator int` and the two overloads of
        `operator+=`, four overloads of a function `f`, and a function `g`.
    */
    static constexpr std::string_view
    source()
    {
        return
            "namespace lib {\n"
            "struct box\n"
            "{\n"
            "    bool operator==(box const&) const;\n"
            "    operator bool() const;\n"
            "    operator int() const;\n"
            "    box& operator+=(int);\n"
            "    box& operator+=(double);\n"
            "};\n"
            "void f(int);\n"
            "void f(double);\n"
            "void f(char);\n"
            "void f(int, int);\n"
            "void g();\n"
            "}\n";
    }

    /*  The input of a lookup over a corpus only: a namespace `lib` with an inline namespace `v2`.

        With `inline-namespace-members: move`, the member `mine` moves to `lib`.
    */
    static constexpr std::string_view
    inlineNamespaceSource()
    {
        return
            "namespace lib {\n"
            "inline namespace v2 {\n"
            "struct mine {};\n"
            "}\n"
            "}\n";
    }

    /*  Build a corpus from the input `source` describes.

        @return The corpus, or the error `Corpus::build` reported.
    */
    static
    Expected<Corpus>
    build(report::Reporter& reporter)
    {
        return build(source(), reporter);
    }

    /*  Build a corpus from `src`: it writes `src` to `input.cpp` of a new
        scratch project named `mrdocs-symbol-lookup`, and builds the corpus
        from the configuration of that project.

        @param src The C++ source written to `input.cpp`.
        @param reporter The reporter the build reports through.
        @param inlineMembers Optional override for `inline-namespace-members`.
        @return The corpus, or the error `Corpus::build` reported.

        The bundled cppreference tagfile is turned off, so the corpus holds
        the symbols of `src` alone.
    */
    static
    Expected<Corpus>
    build(
        std::string_view const src,
        report::Reporter& reporter,
        std::optional<ConfigSchema::InlineNamespaceMembers> const inlineMembers =
            std::nullopt)
    {
        TestProject project =
            makeTestProject("mrdocs-symbol-lookup", {}, reporter);
        BOOST_TEST(files::writeFileText(
            files::appendPath(project.src.path(), "input.cpp"), src)
                .has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        if (inlineMembers)
        {
            config.inlineNamespaceMembers = *inlineMembers;
        }
        return Corpus::build(config, reporter);
    }

    /*  The ID of the symbol `name` names, looked up from the global namespace.

        A name that does not resolve reports a test failure and gives the global ID.
    */
    static
    SymbolID
    contextOf(Corpus const& corpus, std::string_view const name)
    {
        Expected<Symbol const&> const found =
            corpus.lookup(SymbolID::global, name);
        BOOST_TEST(found.has_value());
        MRDOCS_CHECK_OR(found, SymbolID::global);
        return found->id;
    }

    /*  The ID of the first symbol of the corpus named `name`, or the empty ID when there is none.

        The name is qualified.

        A shared name, such as `lib::f`, gives any of its symbols.
    */
    static
    SymbolID
    idOf(Corpus const& corpus, std::string_view const name)
    {
        for (Symbol const& symbol : corpus)
        {
            if (corpus.qualifiedName(symbol) == name)
            {
                return symbol.id;
            }
        }
        return {};
    }

    /*  The ID of the symbol of the corpus that is of the kind `kind` and
        has the qualified name `name`, or the empty ID when the corpus
        holds none.

        A name with overloads also names the overload set, so the kind tells
        which of them a test means.
    */
    static
    SymbolID
    idOf(
        Corpus const& corpus,
        std::string_view const name,
        SymbolKind const kind)
    {
        for (Symbol const& symbol : corpus)
        {
            if (symbol.Kind == kind && corpus.qualifiedName(symbol) == name)
            {
                return symbol.id;
            }
        }
        return {};
    }

    /*  The ID of the function of the corpus with the qualified name `name`
        with the parameters `text` names, such as `(int, int)`.
        The overloads of a name share its qualified name.
    */
    static
    SymbolID
    idOfFunction(
        Corpus const& corpus,
        std::string_view const name,
        std::string_view const text)
    {
        auto const ref = parse<ParsedRef>("f" + std::string(text));
        MRDOCS_CHECK_OR(ref, SymbolID{});
        for (Symbol const& symbol : corpus)
        {
            if (corpus.qualifiedName(symbol) != name || !symbol.isFunction())
            {
                continue;
            }
            auto const& F = symbol.asFunction();
            if (F.Params.size() != ref->FunctionParameters.size())
            {
                continue;
            }
            bool const same = std::ranges::equal(
                F.Params, ref->FunctionParameters,
                [](Param const& param, Polymorphic<Type> const& type)
                {
                    return toString(*param.Type) == toString(*type);
                });
            if (same)
            {
                return symbol.id;
            }
        }
        return {};
    }

    /*  Every name of a member resolves to the member it names, and the
        names nothing has do not resolve.

        A bare name that has no parameter list resolves to the first member
        of the scope that carries it, and an overload set comes before the
        overloads it holds, so a bare `f` and a bare `operator+=` name
        their overload sets.
    */
    void
    testResolvesTheMemberNames()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> built = build(reporter);
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus const& corpus = *built;
        SymbolID const lib = contextOf(corpus, "lib");
        SymbolID const box = contextOf(corpus, "lib::box");

        // A name resolves to the member it names, which the corpus holds
        // under the id of that symbol
        auto const resolves = [&](
            SymbolID const context,
            std::string_view const text,
            SymbolID const id)
        {
            Expected<Symbol const&> const found = corpus.lookup(context, text);
            return found && found->id == id && &*found == &*corpus.get(id);
        };
        BOOST_TEST(resolves(lib, "f(int)",
            idOfFunction(corpus, "lib::f", "(int)")));
        BOOST_TEST(resolves(lib, "f(double)",
            idOfFunction(corpus, "lib::f", "(double)")));
        BOOST_TEST(resolves(lib, "f(char)",
            idOfFunction(corpus, "lib::f", "(char)")));
        BOOST_TEST(resolves(lib, "f(int, int)",
            idOfFunction(corpus, "lib::f", "(int, int)")));
        BOOST_TEST(resolves(box, "operator==",
            idOf(corpus, "lib::box::operator==")));
        BOOST_TEST(resolves(box, "operator bool",
            idOf(corpus, "lib::box::operator bool")));
        BOOST_TEST(resolves(box, "operator int",
            idOf(corpus, "lib::box::operator int")));
        BOOST_TEST(resolves(box, "operator+=(double)",
            idOfFunction(corpus, "lib::box::operator+=", "(double)")));
        BOOST_TEST(resolves(box, "operator+=(int)",
            idOfFunction(corpus, "lib::box::operator+=", "(int)")));
        BOOST_TEST(resolves(lib, "g", idOf(corpus, "lib::g")));
        BOOST_TEST(resolves(lib, "lib::f(double)",
            idOfFunction(corpus, "lib::f", "(double)")));
        BOOST_TEST(resolves(box, "::lib::box::operator bool",
            idOf(corpus, "lib::box::operator bool")));

        // A bare name that has no parameter list resolves to the first member
        // of the scope that carries it, and an overload set comes before the
        // overloads it holds. So a bare `f` and a bare `operator+=` name
        // their overload sets.
        BOOST_TEST(resolves(lib, "f",
            idOf(corpus, "lib::f", SymbolKind::Overloads)));
        BOOST_TEST(resolves(box, "operator+=",
            idOf(corpus, "lib::box::operator+=", SymbolKind::Overloads)));

        // A name nothing has does not resolve
        BOOST_TEST(!corpus.lookup(lib, "missing").has_value());
        BOOST_TEST(!corpus.lookup(box, "operator-").has_value());
    }

    /*  For the scopes `lib` and `lib::box` of the corpus built from
        `source()`, the members the index's tables give for a component are
        the same as the members a walk over the members finds, in the same
        order, and the transparent members agree too.
    */
    void
    testCandidatesAreTheSameInMemberOrder()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> built = build(reporter);
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus const& corpus = *built;
        // No tagfile is given, and the members of a scope are the ones
        // the index's tables record for it
        detail::NameIndex index;
        index.insert(corpus.globalNamespace(), corpus);
        for (Symbol const& symbol: corpus)
        {
            index.insert(symbol, corpus);
        }
        detail::LookupState<Symbol const*> state;
        detail::CorpusLookupOperations const source(corpus, index);

        for (auto const& [scopeName, texts] : {
            std::pair{"lib", std::vector<std::string_view>{
                "f", "g", "missing", "operator-"}},
            std::pair{"lib::box", std::vector<std::string_view>{
                "operator==", "operator bool", "operator+=", "operator-",
                "missing"}}})
        {
            Symbol const& s = *corpus.get(contextOf(corpus, scopeName));
            Symbol const* const scope = &s;
            for (std::string_view const text : texts)
            {
                auto ref = parse<ParsedRef>(text);
                BOOST_TEST(ref.has_value());
                if (!ref)
                {
                    continue;
                }
                // The members the index gives, in the order the scope lists
                // them, are the ones a walk over the members finds
                llvm::SmallVector<SymbolID, 8> fromScan;
                llvm::SmallVector<Symbol const*, 8> fromIndex;
                BOOST_TEST(scanCandidates(
                    corpus, s, ref->Components.back(), fromScan));
                detail::appendMembersNamed(
                    source, state, scope, ref->Components.back(), fromIndex);
                BOOST_TEST(fromScan.size() == fromIndex.size());
                BOOST_TEST(std::equal(
                    fromScan.begin(), fromScan.end(),
                    fromIndex.begin(), fromIndex.end(),
                    [](SymbolID const& id, Symbol const* const member)
                    {
                        return member && member->id == id;
                    }));

                llvm::SmallVector<SymbolID, 8> scanTransparent;
                scanTransparentMembers(corpus, s, scanTransparent);
                Optional<detail::ScopeMembers const&> const table =
                    index.scopeMembers(s.id);
                BOOST_TEST(table.has_value());
                MRDOCS_CHECK_OR_CONTINUE(table);
                BOOST_TEST(std::ranges::equal(
                    scanTransparent, table->transparent, {}, {},
                    [](detail::ScopeMembers::Entry const& entry)
                    {
                        return entry.symbol->id;
                    }));
            }
        }
    }

    /*  A reference that writes a parameter list picks the overload with
        those parameters, a conversion component picks the conversion
        function, and an operator component picks the function that
        overloads it.

        The four overloads of `f` share a name, and three of them a parameter
        count, so only the parameter types tell `f(double)` from `f(char)`. The
        names `missing` and `operator-` resolve to nothing.
    */
    void
    testPicksTheExactOverload()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> built = build(reporter);
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus const& corpus = *built;
        SymbolID const lib = contextOf(corpus, "lib");
        SymbolID const box = contextOf(corpus, "lib::box");

        auto const exact = corpus.lookup(lib, "f(double)");
        BOOST_TEST(exact.has_value());
        if (exact)
        {
            auto const& f = exact->asFunction();
            BOOST_TEST(f.Params.size() == 1u);
            BOOST_TEST(exact->Name == "f");
        }

        auto const conv = corpus.lookup(box, "operator bool");
        BOOST_TEST(conv.has_value());
        if (conv)
        {
            BOOST_TEST(conv->asFunction().FuncClass == FunctionClass::Conversion);
        }

        auto const eq = corpus.lookup(box, "operator==");
        BOOST_TEST(eq.has_value());
        if (eq)
        {
            BOOST_TEST(
                eq->asFunction().OverloadedOperator == OperatorKind::EqualEqual);
        }

        BOOST_TEST(!corpus.lookup(lib, "missing").has_value());
        BOOST_TEST(!corpus.lookup(box, "operator-").has_value());
    }

    /*  A member moved out of an inline namespace is found in the namespace around it alone.

        The corpus holds `mine` as `lib::mine`, and no `lib::v2`.
    */
    void
    testMemberMovedOutOfInlineNamespace()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> built = build(
            inlineNamespaceSource(),
            reporter,
            ConfigSchema::InlineNamespaceMembers::Move);
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus const& corpus = *built;
        // No tagfile is given, and the members of a scope are the ones
        // the index's tables record for it
        detail::NameIndex index;
        index.insert(corpus.globalNamespace(), corpus);
        for (Symbol const& symbol: corpus)
        {
            index.insert(symbol, corpus);
        }
        detail::LookupState<Symbol const*> state;
        detail::CorpusLookupOperations const source(corpus, index);
        Symbol const* const global = &corpus.globalNamespace();

        SymbolID const mine = idOf(corpus, "lib::mine");
        BOOST_TEST(mine != SymbolID{});
        Symbol const* const found =
            detail::resolveName(source, state, global, "lib::mine");
        BOOST_TEST(found != nullptr);
        if (found && mine != SymbolID{})
        {
            BOOST_TEST(found->id == mine);
        }
        for (std::string_view const name: {"lib::v2", "lib::v2::mine"})
        {
            BOOST_TEST(
                detail::resolveName(source, state, global, name) == nullptr);
        }
    }

    /*  Check that a default node of a source is empty and means no node.

        Every operation takes it and answers with an empty node, list or
        text.
    */
    template <detail::LookupSource S>
    static
    void
    checkEmptyNode(S const& source)
    {
        typename S::Node const none{};
        BOOST_TEST(!none);
        BOOST_TEST(static_cast<bool>(source.global()));
        BOOST_TEST(!source.parent(source.global()));
        BOOST_TEST(!source.parent(none));
        ParsedRefComponent component;
        component.Name = "g";
        auto const members = source.visibleMembers(none, component);
        BOOST_TEST(members.begin() == members.end());
        BOOST_TEST(source.bases(none).empty());
        BOOST_TEST(!source.aliasTarget(none).node);
        BOOST_TEST(source.aliasTarget(none).text.empty());
        BOOST_TEST(source.name(none).empty());
        BOOST_TEST(!source.aliasedType(none));
        BOOST_TEST(!source.function(none).isFunction);
        BOOST_TEST(!source.templ(none).present);
        BOOST_TEST(source.argumentsText(none).empty());
    }

    // A default node means no node in the three sources.
    static
    void
    testDefaultNodeIsEmpty()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> const corpus = build("void g();\n", reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        detail::NameIndex names;
        names.insert(corpus->globalNamespace(), *corpus);
        for (Symbol const& symbol: *corpus)
        {
            names.insert(symbol, *corpus);
        }
        detail::tagfile::TagfileIndex files;
        BOOST_TEST(files.insert(
            "<tagfile><compound kind=\"class\"><name>lib::box</name>"
            "<filename>box.html</filename></compound></tagfile>",
            "https://lib.example/").has_value());
        detail::CorpusLookupOperations const symbols(*corpus, names);
        checkEmptyNode(symbols);
        checkEmptyNode(files);
        checkEmptyNode(detail::UnionLookupOperations(symbols, files));
    }

    /*  Run the tests of the suite. */
    void
    run()
    {
        testResolvesTheMemberNames();
        testCandidatesAreTheSameInMemberOrder();
        testMemberMovedOutOfInlineNamespace();
        testPicksTheExactOverload();
        testDefaultNodeIsEmpty();
    }
};

TEST_SUITE(
    LookupTest,
    "clang.mrdocs.detail.Corpus.Lookup.LookupSource");

} // mrdocs
