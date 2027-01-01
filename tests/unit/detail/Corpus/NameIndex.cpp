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
#include <mrdocs/detail/Corpus/CorpusLookupOperations.hpp>
#include <mrdocs/detail/Corpus/Lookup.hpp>
#include <mrdocs/detail/Corpus/NameIndex.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mrdocs {

/*  Compare the private tables of two name indices, to check that the
    order of the insertions, or an erase followed by an insertion, leaves
    the tables a fresh index has.
*/
struct detail::NameIndexTestAccess
{
    /*  Return whether two indices hold the same tables.

        The scopes have the same members in the same buckets, in the same
        order, and the members the same scopes and places.
    */
    static
    bool
    equal(NameIndex const& a, NameIndex const& b)
    {
        auto const sameTables = [](
            auto const& left, auto const& right, auto const& sameValue)
        {
            return left.size() == right.size() &&
                std::ranges::all_of(left, [&](auto const& element)
                {
                    auto const it = right.find(element.first);
                    return it != right.end() &&
                        sameValue(element.second, it->second);
                });
        };
        return sameTables(a.corpusScopeMembers_, b.corpusScopeMembers_,
                [](ScopeMembers const& left, ScopeMembers const& right)
                {
                    return left.byName == right.byName &&
                        left.conversions == right.conversions &&
                        left.transparent == right.transparent;
                }) &&
            sameTables(a.corpusMemberScopes_, b.corpusMemberScopes_,
                [](MemberScopes const& left, MemberScopes const& right)
                {
                    return left.entries == right.entries;
                });
    }
};

/*  Return the name index a corpus keeps, which no member of the corpus gives.

    `NameIndexOfCorpus` below defines it: an explicit instantiation may
    name a private member.
*/
detail::NameIndex const&
nameIndexOf(Corpus const& corpus);

/*  Define `nameIndexOf` with a pointer to the private name index of a corpus.

    Only an explicit instantiation can name the private member, and the
    friend it defines is what the test calls.
*/
template <detail::NameIndex Corpus::* Member>
struct NameIndexOfCorpus
{
    friend
    detail::NameIndex const&
    nameIndexOf(Corpus const& corpus)
    {
        return corpus.*Member;
    }
};

template struct NameIndexOfCorpus<&Corpus::nameIndex_>;

/*  The unit tests of `detail::NameIndex`. */
struct NameIndexTest
{
    /*  A corpus built from a source and a tagfile.

        `project` holds the scratch directories and `corpus` the corpus,
        whose tagfiles the indices under test read.
    */
    struct Fixture
    {
        // The reporter of the build, set to `fatal` so the run is quiet
        report::Reporter reporter;
        // The scratch project with `input.cpp` and `lib.tag`
        std::optional<TestProject> project;
        // The corpus built from the project
        std::optional<Corpus> corpus;
    };

    /*  Build the corpus of a source and a tagfile, with the library `lib` excluded so it is a dependency.

        @param inlineMembers Where the members of inline namespaces go;
        `move` puts them in the enclosing namespace.
        @param excludeLib Whether the symbols of `lib` are excluded.
    */
    static void
    build(
        Fixture& f,
        std::string_view const source,
        std::string_view const tagfile,
        ConfigSchema::InlineNamespaceMembers const inlineMembers =
            ConfigSchema::InlineNamespaceMembers::Keep,
        bool const excludeLib = true)
    {
        f.reporter.setMinimumLevel(report::Level::fatal);
        f.project.emplace(
            makeTestProject("mrdocs-name-index", {}, f.reporter));
        TestProject& project = *f.project;
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"), source).has_value());
        std::string const tagfilePath = files::appendPath(root, "lib.tag");
        BOOST_TEST(files::writeFileText(tagfilePath, tagfile).has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        config.inheritBaseMembers = ConfigSchema::BaseMemberInheritance::Never;
        config.inlineNamespaceMembers = inlineMembers;
        Expected<SymbolGlobPattern> glob = SymbolGlobPattern::create("lib::**");
        BOOST_TEST(glob.has_value());
        MRDOCS_CHECK_OR(glob);
        if (excludeLib)
        {
            config.excludeSymbols.push_back(*std::move(glob));
        }
        config.inputTagfiles = {
            PathMapEntry{
                files::makePosixStyle(tagfilePath), "https://lib.example/"}};
        Expected<Corpus> corpus = Corpus::build(config, f.reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        f.corpus.emplace(*std::move(corpus));
    }

    /*  Return the global namespace, then the other symbols in the order the corpus iterates them. */
    static std::vector<Symbol const*>
    symbolsOf(Corpus const& corpus)
    {
        std::vector<Symbol const*> result{&corpus.globalNamespace()};
        for (Symbol const& symbol: corpus)
        {
            result.push_back(&symbol);
        }
        return result;
    }

    /*  Insert symbols into an index in the given order. */
    static void
    insertAll(
        detail::NameIndex& index,
        std::vector<Symbol const*> const& symbols,
        Corpus const& corpus)
    {
        for (Symbol const* const symbol: symbols)
        {
            index.insert(*symbol, corpus);
        }
    }

    /*  Return the symbol a qualified name names in a corpus, or null. */
    static Symbol const*
    symbolNamed(Corpus const& corpus, std::string_view const name)
    {
        Expected<Symbol const&> const found =
            corpus.lookup(SymbolID::global, name);
        return found ? &*found : nullptr;
    }

    /*  Return what a name looked up from a scope finds through an index, or null. */
    static Symbol const*
    resolveIn(
        Corpus const& corpus,
        detail::NameIndex const& index,
        Symbol const* const scope,
        std::string_view const name)
    {
        detail::CorpusLookupOperations const source(corpus, index);
        detail::LookupState<Symbol const*> state;
        return detail::resolveName(source, state, scope, name);
    }

    /*  Return the first base class a record has through an index, or nothing. */
    static std::optional<std::pair<Symbol const*, std::string>>
    firstBase(
        Corpus const& corpus,
        detail::NameIndex const& index,
        Symbol const& record)
    {
        detail::CorpusLookupOperations const source(corpus, index);
        detail::LookupState<Symbol const*> state;
        std::vector<detail::NodeAndText<Symbol const*>> const& bases =
            detail::cachedBaseClasses(source, state, &record);
        if (bases.empty())
        {
            return std::nullopt;
        }
        return std::pair(bases.front().node, bases.front().text);
    }

    /*  Return the target an alias has through an index. */
    static Symbol const*
    targetOf(
        Corpus const& corpus,
        detail::NameIndex const& index,
        Symbol const& alias)
    {
        detail::CorpusLookupOperations const source(corpus, index);
        detail::LookupState<Symbol const*> state;
        return detail::cachedAliasTarget(source, state, &alias);
    }

    /*  Take a symbol out of a corpus and of an index, as `Corpus::extract` does for the index of the corpus. */
    static Polymorphic<Symbol>
    eraseFrom(
        Corpus& corpus,
        detail::NameIndex& index,
        SymbolID const& id)
    {
        Polymorphic<Symbol> held = corpus.extract(id);
        BOOST_TEST(!isNull(held));
        if (!isNull(held))
        {
            index.erase(*held, corpus);
        }
        return held;
    }

    /*  Give a symbol back to a corpus and to an index, as `Corpus::insert` does for the index of the corpus. */
    static void
    insertInto(
        Corpus& corpus,
        detail::NameIndex& index,
        Polymorphic<Symbol> symbol)
    {
        MRDOCS_CHECK_OR(!isNull(symbol));
        Symbol const& held = *symbol;
        if (corpus.insert(std::move(symbol)))
        {
            index.insert(held, corpus);
        }
    }

    // A project with records, aliases, inline namespaces, overload sets,
    // the dependencies `lib::widget` and `lib::node` that the tagfile
    // documents, a base written as a specialization of the dependency
    // `lib::box`, and an alias of a dependency
    static constexpr std::string_view orderSource =
        "namespace lib {\n"
        "struct widget { void show(); };\n"
        "struct node {};\n"
        "template <class T> struct box {};\n"
        "}\n"
        "namespace proj {\n"
        "inline namespace v1 { struct inside {}; enum color { red }; }\n"
        "struct base { void f(int); void f(char); operator bool() const; };\n"
        "struct middle : base {};\n"
        "struct derived : middle, lib::widget {};\n"
        "struct boxed : lib::box<int> {};\n"
        "using widget_alias = lib::widget;\n"
        "using derived_alias = derived;\n"
        "using node_alias = lib::node;\n"
        "struct holder { lib::node n; };\n"
        "}\n";

    static constexpr std::string_view orderTagfile =
        "<tagfile>\n"
        "  <compound kind=\"namespace\">\n"
        "    <name>lib</name>\n"
        "    <filename>lib.html</filename>\n"
        "  </compound>\n"
        "  <compound kind=\"struct\">\n"
        "    <name>lib::widget</name>\n"
        "    <filename>widget.html</filename>\n"
        "  </compound>\n"
        "  <compound kind=\"struct\">\n"
        "    <name>lib::node</name>\n"
        "    <filename>node.html</filename>\n"
        "  </compound>\n"
        "</tagfile>\n";

    /*  The index does not depend on the order the symbols are inserted in.

        The symbols of the corpus of `orderSource` are inserted in the
        order the corpus iterates them, in the reverse order, and in three
        shuffled orders, each into an index of its own, and every index
        equals the one of the corpus order. The corpus order has entries in
        every table, so the comparison covers them.
    */
    void
    testOrderDoesNotMatter()
    {
        Fixture f;
        build(f, orderSource, orderTagfile);
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::vector<Symbol const*> symbols = symbolsOf(corpus);

        detail::NameIndex inCorpusOrder;
        insertAll(inCorpusOrder, symbols, corpus);

        // Every table holds entries, so the comparisons below compare them
        Symbol const* const boxed = symbolNamed(corpus, "proj::boxed");
        Symbol const* const alias = symbolNamed(corpus, "proj::node_alias");
        Symbol const* const widget = symbolNamed(corpus, "lib::widget");
        Symbol const* const proj = symbolNamed(corpus, "proj");
        BOOST_TEST(boxed);
        BOOST_TEST(alias);
        BOOST_TEST(widget);
        BOOST_TEST(proj);
        MRDOCS_CHECK_OR(boxed && alias && widget && proj);
        BOOST_TEST(inCorpusOrder.scopeMembers(proj->id).has_value());
        BOOST_TEST(!inCorpusOrder.scopesThatList(boxed->id).empty());

        // The answers that need a lookup of a written name
        auto const base = firstBase(corpus, inCorpusOrder, *boxed);
        BOOST_TEST(base.has_value());
        MRDOCS_CHECK_OR(base);
        BOOST_TEST(base->first != nullptr);
        MRDOCS_CHECK_OR(base->first);
        BOOST_TEST(corpus.qualifiedName(*base->first) == "lib::box");
        BOOST_TEST(targetOf(corpus, inCorpusOrder, *alias) ==
            symbolNamed(corpus, "lib::node"));
        BOOST_TEST(corpus.tagfileURL(*widget).has_value());

        std::ranges::reverse(symbols);
        detail::NameIndex inReverseOrder;
        insertAll(inReverseOrder, symbols, corpus);
        BOOST_TEST(detail::NameIndexTestAccess::equal(
            inCorpusOrder, inReverseOrder));

        std::mt19937 shuffle(36);
        for (int run = 0; run < 3; ++run)
        {
            std::ranges::shuffle(symbols, shuffle);
            detail::NameIndex inShuffledOrder;
            insertAll(inShuffledOrder, symbols, corpus);
            BOOST_TEST(detail::NameIndexTestAccess::equal(
                inCorpusOrder, inShuffledOrder));
            BOOST_TEST(firstBase(corpus, inShuffledOrder, *boxed) == base);
        }
    }

    /*  The name index a built corpus keeps equals an index that inserted the finished symbols once.

        The builder inserts every symbol as it enters the corpus, and the
        finalizers change symbols with the index live, so the index the
        corpus ends with went through many erases and insertions. It is
        compared with `NameIndexTestAccess::equal` to a fresh index that
        inserted every symbol of the corpus of `orderSource` once. Each
        symbol is also looked up by its name from its parent, and a few
        names that go through bases, aliases and inline namespaces from
        the global namespace, with the index of the corpus
        (`Corpus::lookup`) and with the fresh one, and both find the same
        symbol. A finalization step that left the index behind the symbols
        would show only as a wrong link.
    */
    void
    testCorpusIndexMatchesFresh()
    {
        Fixture f;
        build(f, orderSource, orderTagfile);
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        detail::NameIndex fresh;
        insertAll(fresh, symbolsOf(corpus), corpus);
        BOOST_TEST(detail::NameIndexTestAccess::equal(
            nameIndexOf(corpus), fresh));

        // A lookup through the fresh index, permissive as `Corpus::lookup` is
        auto const viaFresh =
            [&](Symbol const* scope, std::string_view name) -> Symbol const*
        {
            detail::CorpusLookupOperations const source(corpus, fresh);
            detail::LookupState<Symbol const*> state;
            state.permissive = true;
            return scope ? detail::resolveName(source, state, scope, name) : nullptr;
        };
        auto const viaCorpus =
            [&](SymbolID const& scope, std::string_view name) -> Symbol const*
        {
            Expected<Symbol const&> const found = corpus.lookup(scope, name);
            return found ? &*found : nullptr;
        };

        std::size_t compared = 0;
        for (Symbol const& symbol : corpus)
        {
            BOOST_TEST(corpus.tagfileURL(symbol).has_value() ==
                (corpus.qualifiedName(symbol) == "lib" ||
                 corpus.qualifiedName(symbol) == "lib::widget" ||
                 corpus.qualifiedName(symbol) == "lib::node"));
            MRDOCS_CHECK_OR_CONTINUE(!symbol.Name.empty() && symbol.Parent);
            Optional<Symbol const&> const parent = corpus.get(symbol.Parent);
            MRDOCS_CHECK_OR_CONTINUE(parent);
            BOOST_TEST(viaCorpus(symbol.Parent, symbol.Name) ==
                viaFresh(&*parent, symbol.Name));
            ++compared;
        }
        BOOST_TEST(compared > 10);

        Symbol const* const global = &corpus.globalNamespace();
        for (std::string_view const name : {
                 "proj::derived::f", "proj::derived::show",
                 "proj::derived_alias::f", "proj::widget_alias",
                 "proj::boxed", "proj::inside", "proj::red",
                 "lib::widget::show"})
        {
            Symbol const* const expected = viaFresh(global, name);
            BOOST_TEST(viaCorpus(SymbolID::global, name) == expected);
        }
        BOOST_TEST(viaCorpus(SymbolID::global, "proj::derived::f") != nullptr);
    }

    // A project where `n::base` hides `::base` from `n`, an alias of
    // `n::base`, and a variable `n::v` that hides `::v`
    static constexpr std::string_view eraseSource =
        "struct base { void outer(); };\n"
        "int v;\n"
        "namespace n {\n"
        "struct base { void inner(); };\n"
        "struct derived : base {};\n"
        "using alias = base;\n"
        "struct lonely : base {};\n"
        "int v;\n"
        "}\n";

    /*  Erasing a base class makes its derived class look the written name up again.

        `n::derived` derives from `n::base`. Once `n::base` is erased, the
        written name `base` finds `::base` from `n`, so a lookup of
        `n::derived::outer` finds the member of `::base`, and inserting
        `n::base` again gives back an index that never lost it.
    */
    void
    testEraseBase()
    {
        Fixture f;
        build(f, eraseSource, "<tagfile></tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus& corpus = *f.corpus;
        Symbol const* const outerBase = symbolNamed(corpus, "base");
        Symbol const* const innerBase = symbolNamed(corpus, "n::base");
        Symbol const* const derived = symbolNamed(corpus, "n::derived");
        Symbol const* const global = &corpus.globalNamespace();
        BOOST_TEST(outerBase);
        BOOST_TEST(innerBase);
        BOOST_TEST(derived);
        MRDOCS_CHECK_OR(outerBase && innerBase && derived && global);
        BOOST_TEST(outerBase != innerBase);

        std::vector<Symbol const*> const symbols = symbolsOf(corpus);
        detail::NameIndex reference;
        insertAll(reference, symbols, corpus);
        detail::NameIndex index;
        insertAll(index, symbols, corpus);

        auto const before = firstBase(corpus, index, *derived);
        BOOST_TEST(before.has_value());
        MRDOCS_CHECK_OR(before);
        BOOST_TEST(before->first == innerBase);
        BOOST_TEST(resolveIn(corpus, index, global, "n::derived::outer") == nullptr);

        Polymorphic<Symbol> held = eraseFrom(corpus, index, innerBase->id);
        auto const after = firstBase(corpus, index, *derived);
        BOOST_TEST(after.has_value());
        MRDOCS_CHECK_OR(after);
        BOOST_TEST(after->first == outerBase);
        BOOST_TEST(after->second == "base");
        Symbol const* const outer =
            resolveIn(corpus, index, global, "n::derived::outer");
        BOOST_TEST(outer != nullptr);
        if (outer)
        {
            BOOST_TEST(outer->Parent == outerBase->id);
        }
        BOOST_TEST(resolveIn(corpus, index, global, "n::base") == nullptr);

        insertInto(corpus, index, std::move(held));
        BOOST_TEST(detail::NameIndexTestAccess::equal(reference, index));
    }

    /*  Erasing an alias target changes what the alias names, and erasing a base with no other one leaves it unresolved.

        The alias `n::alias`, written `base`, names `n::base`. Once
        `n::base` is erased, it names `::base`; once `::base` is erased
        too, it names nothing, and so does the base of `n::lonely`.
        Inserting both again gives back an index that never lost them.
    */
    void
    testEraseAliasTarget()
    {
        Fixture f;
        build(f, eraseSource, "<tagfile></tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus& corpus = *f.corpus;
        Symbol const* const outerBase = symbolNamed(corpus, "base");
        Symbol const* const innerBase = symbolNamed(corpus, "n::base");
        Symbol const* const alias = symbolNamed(corpus, "n::alias");
        Symbol const* const lonely = symbolNamed(corpus, "n::lonely");
        BOOST_TEST(outerBase);
        BOOST_TEST(innerBase);
        BOOST_TEST(alias);
        BOOST_TEST(lonely);
        MRDOCS_CHECK_OR(outerBase && innerBase && alias && lonely);

        std::vector<Symbol const*> const symbols = symbolsOf(corpus);
        detail::NameIndex reference;
        insertAll(reference, symbols, corpus);
        detail::NameIndex index;
        insertAll(index, symbols, corpus);

        BOOST_TEST(targetOf(corpus, index, *alias) == innerBase);

        Polymorphic<Symbol> inner = eraseFrom(corpus, index, innerBase->id);
        BOOST_TEST(targetOf(corpus, index, *alias) == outerBase);

        Polymorphic<Symbol> outer = eraseFrom(corpus, index, outerBase->id);
        BOOST_TEST(targetOf(corpus, index, *alias) == nullptr);
        auto const base = firstBase(corpus, index, *lonely);
        BOOST_TEST(base.has_value());
        MRDOCS_CHECK_OR(base);
        BOOST_TEST(base->first == nullptr);
        BOOST_TEST(base->second == "base");

        insertInto(corpus, index, std::move(outer));
        insertInto(corpus, index, std::move(inner));
        BOOST_TEST(detail::NameIndexTestAccess::equal(reference, index));
    }

    /*  Erasing a member makes a lookup that found it find the next candidate, or fail.

        A lookup of `v` from `n` finds `n::v`. Once `n::v` is erased, it
        finds `::v`, and a lookup of `n::v` fails. Inserting `n::v` again
        gives back an index that never lost it.
    */
    void
    testEraseMember()
    {
        Fixture f;
        build(f, eraseSource, "<tagfile></tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus& corpus = *f.corpus;
        Symbol const* const outerV = symbolNamed(corpus, "v");
        Symbol const* const innerV = symbolNamed(corpus, "n::v");
        Symbol const* const n = symbolNamed(corpus, "n");
        Symbol const* const global = &corpus.globalNamespace();
        BOOST_TEST(outerV);
        BOOST_TEST(innerV);
        BOOST_TEST(n);
        MRDOCS_CHECK_OR(outerV && innerV && n && global);

        std::vector<Symbol const*> const symbols = symbolsOf(corpus);
        detail::NameIndex reference;
        insertAll(reference, symbols, corpus);
        detail::NameIndex index;
        insertAll(index, symbols, corpus);

        BOOST_TEST(resolveIn(corpus, index, n, "v") == innerV);
        Polymorphic<Symbol> held = eraseFrom(corpus, index, innerV->id);
        BOOST_TEST(resolveIn(corpus, index, n, "v") == outerV);
        BOOST_TEST(resolveIn(corpus, index, global, "n::v") == nullptr);

        insertInto(corpus, index, std::move(held));
        BOOST_TEST(resolveIn(corpus, index, n, "v") == innerV);
        BOOST_TEST(detail::NameIndexTestAccess::equal(reference, index));
    }

    // A project with the overload set `n::f`, which a lookup of `f` from
    // `n` finds
    static constexpr std::string_view overloadSource =
        "namespace n {\n"
        "void f(int);\n"
        "void f(char);\n"
        "struct user {};\n"
        "}\n";

    /*  Erasing and inserting an overload set again three times gives back an untouched index.

        The set `n::f` is erased and inserted three times. After each round
        the lookup of `f` from `n` finds the set again, and the index equals
        one that never lost it, so nothing it keeps grows with the updates.
    */
    void
    testEraseOverloadSet()
    {
        Fixture f;
        build(f, overloadSource, "<tagfile></tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus& corpus = *f.corpus;
        Symbol const* const n = symbolNamed(corpus, "n");
        Symbol const* const set = symbolNamed(corpus, "n::f");
        BOOST_TEST(n);
        BOOST_TEST(set);
        MRDOCS_CHECK_OR(n && set);
        BOOST_TEST(set->isOverloads());
        SymbolID const setID = set->id;

        std::vector<Symbol const*> const symbols = symbolsOf(corpus);
        detail::NameIndex reference;
        insertAll(reference, symbols, corpus);
        detail::NameIndex index;
        insertAll(index, symbols, corpus);

        for (int round = 0; round < 3; ++round)
        {
            Polymorphic<Symbol> held = eraseFrom(corpus, index, setID);
            Symbol const* const erased = isNull(held) ? nullptr : &*held;
            BOOST_TEST(resolveIn(corpus, index, n, "f") != erased);
            insertInto(corpus, index, std::move(held));
            BOOST_TEST(resolveIn(corpus, index, n, "f") == erased);
            BOOST_TEST(detail::NameIndexTestAccess::equal(reference, index));
        }
    }

    // A project where `app::middle` hides `::middle` from `app`, the scope
    // `app::derived` writes its base in
    static constexpr std::string_view shadowSource =
        "struct middle {};\n"
        "namespace app {\n"
        "struct middle {};\n"
        "struct derived : middle {};\n"
        "}\n";

    /*  A closer declaration that arrives after a written name was looked up wins.

        The corpus loses `app::middle` before the index is filled, so the
        written base `middle` of `app::derived` finds `::middle`, after the
        lookup searched `middle` in `app` and found nothing. Once
        `app::middle` is inserted, the base is `app::middle`, and the index equals one filled with every symbol.
    */
    void
    testCloserDeclarationArrives()
    {
        Fixture f;
        build(f, shadowSource, "<tagfile></tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus& corpus = *f.corpus;
        Symbol const* const outerMiddle = symbolNamed(corpus, "middle");
        Symbol const* const innerMiddle = symbolNamed(corpus, "app::middle");
        Symbol const* const derived = symbolNamed(corpus, "app::derived");
        BOOST_TEST(outerMiddle);
        BOOST_TEST(innerMiddle);
        BOOST_TEST(derived);
        MRDOCS_CHECK_OR(outerMiddle && innerMiddle && derived);

        detail::NameIndex reference;
        insertAll(reference, symbolsOf(corpus), corpus);

        Polymorphic<Symbol> held = corpus.extract(innerMiddle->id);
        BOOST_TEST(!isNull(held));
        MRDOCS_CHECK_OR(!isNull(held));
        detail::NameIndex index;
        insertAll(index, symbolsOf(corpus), corpus);
        auto const before = firstBase(corpus, index, *derived);
        BOOST_TEST(before.has_value());
        MRDOCS_CHECK_OR(before);
        BOOST_TEST(before->first == outerMiddle);

        insertInto(corpus, index, std::move(held));
        auto const after = firstBase(corpus, index, *derived);
        BOOST_TEST(after.has_value());
        MRDOCS_CHECK_OR(after);
        BOOST_TEST(after->first == innerMiddle);
        BOOST_TEST(detail::NameIndexTestAccess::equal(reference, index));
    }

    /*  An alias written with its own name names the class the extraction recorded.

        In `typedef struct point { int x; } point;`, a lookup of the text
        `point` finds the typedef itself, so only the recorded symbol leads
        to the class. The library is excluded, so the lookup of the text
        comes first.
    */
    void
    testAliasNamedAsItsTarget()
    {
        Fixture f;
        build(f,
            "namespace lib { typedef struct point { int x; } point; }\n"
            "using position = lib::point;\n"
            "struct dot : lib::point {};\n",
            "<tagfile></tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        detail::NameIndex index;
        insertAll(index, symbolsOf(corpus), corpus);
        detail::CorpusLookupOperations const source(corpus, index);
        std::size_t found = 0;
        for (Symbol const& symbol: corpus)
        {
            MRDOCS_CHECK_OR_CONTINUE(
                symbol.isTypedef() && symbol.Name == "point");
            ++found;
            detail::NodeAndText<Symbol const*> const written =
                source.aliasTarget(&symbol);
            BOOST_TEST(written.node != nullptr);
            BOOST_TEST(written.lookupFirst);
            Symbol const* const target = targetOf(corpus, index, symbol);
            BOOST_TEST(target != nullptr);
            MRDOCS_CHECK_OR_CONTINUE(target);
            BOOST_TEST(target->isRecord());
        }
        BOOST_TEST(found == 1);
    }

    /*  Shrinking the index changes neither its tables nor what a lookup finds.

        An index that inserted every symbol of the corpus of `orderSource`
        is copied, the copy is kept as it is, and the index shrinks: it
        still equals the copy, and a lookup of a name that goes through a
        base class finds the same symbol in both.
    */
    void
    testShrinkToFit()
    {
        Fixture f;
        build(f, orderSource, orderTagfile);
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        detail::NameIndex index;
        insertAll(index, symbolsOf(corpus), corpus);
        detail::NameIndex const unshrunk = index;
        index.shrink_to_fit();
        BOOST_TEST(detail::NameIndexTestAccess::equal(index, unshrunk));

        Symbol const* const global = &corpus.globalNamespace();
        Symbol const* const found =
            resolveIn(corpus, index, global, "proj::derived::f");
        BOOST_TEST(found != nullptr);
        BOOST_TEST(found ==
            resolveIn(corpus, unshrunk, global, "proj::derived::f"));
    }

    /*  A corpus and an index that take the symbols of a source one at a time,
        by name, in the order a test picks.
    */
    struct Walk
    {
        // The built corpus, which holds the symbols inserted so far
        Fixture fixture;
        // The symbols the corpus does not hold, by name. The corpus always
        // holds the global namespace
        std::map<std::string, Polymorphic<Symbol>, std::less<>> held;
        // The name of every symbol of the source
        std::unordered_map<SymbolID, std::string> names;
        // The index under test
        detail::NameIndex index;

        /*  Build the corpus of a source, and take every symbol but the global namespace out of it. */
        explicit
        Walk(std::string_view const source)
        {
            build(fixture, source, "<tagfile></tagfile>\n",
                ConfigSchema::InlineNamespaceMembers::Keep, false);
            MRDOCS_CHECK_OR(fixture.corpus);
            std::vector<SymbolID> ids;
            for (Symbol const* const symbol: symbolsOf(*fixture.corpus))
            {
                names.emplace(symbol->id, qualifiedName(*symbol));
                if (symbol->id != SymbolID::global)
                {
                    ids.push_back(symbol->id);
                }
            }
            for (SymbolID const& id: ids)
            {
                held.emplace(names.at(id), fixture.corpus->extract(id));
            }
        }

        /*  Return the qualified name of a symbol, `::` for the global namespace. */
        std::string
        qualifiedName(Symbol const& symbol) const
        {
            if (symbol.id == SymbolID::global)
            {
                return "::";
            }
            if (symbol.Parent == SymbolID::global)
            {
                return symbol.isNamespace() ? symbol.Name : "::" + symbol.Name;
            }
            Optional<Symbol const&> const parent = fixture.corpus->get(symbol.Parent);
            return qualifiedName(*parent) + "::" + symbol.Name;
        }

        /*  Give a symbol to the corpus, and return it. */
        Symbol const&
        give(std::string_view const name)
        {
            if (name == "::")
            {
                return fixture.corpus->globalNamespace();
            }
            auto node = held.extract(held.find(name));
            SymbolID const id = node.mapped()->id;
            BOOST_TEST(fixture.corpus->insert(std::move(node.mapped())));
            return *fixture.corpus->get(id);
        }

        /*  Insert a symbol in the corpus and in the index. */
        void
        insert(std::string_view const name)
        {
            index.insert(give(name), *fixture.corpus);
        }

        /*  Take a symbol out of the corpus and of the index. */
        void
        erase(std::string const& name)
        {
            auto const it = std::ranges::find(
                names, name, &std::pair<SymbolID const, std::string>::second);
            held.emplace(name, eraseFrom(*fixture.corpus, index, it->first));
        }

        /*  Return the name of the symbol an alias names, empty for none. */
        std::string
        target(std::string_view const alias) const
        {
            for (Symbol const& symbol: *fixture.corpus)
            {
                if (names.at(symbol.id) == alias)
                {
                    Symbol const* const found =
                        targetOf(*fixture.corpus, index, symbol);
                    return found ? names.at(found->id) : std::string();
                }
            }
            return {};
        }

        /*  Return the names of the bases of a record, in written order, without the ones that name nothing. */
        std::string
        bases(std::string_view const record) const
        {
            detail::CorpusLookupOperations const source(*fixture.corpus, index);
            detail::LookupState<Symbol const*> state;
            std::string result;
            for (Symbol const& symbol: *fixture.corpus)
            {
                if (names.at(symbol.id) != record)
                {
                    continue;
                }
                for (detail::NodeAndText<Symbol const*> const& base:
                     detail::cachedBaseClasses(source, state, &symbol))
                {
                    if (base.node)
                    {
                        result += (result.empty() ? "" : ", ") +
                            names.at(base.node->id);
                    }
                }
            }
            return result;
        }
    };

    /*  A base names the closest declaration the corpus holds after each symbol that arrives or leaves.

        `lib::derived`, which derives from `lib::middle`, is inserted
        before it, so its base is `::middle` until `lib::middle` arrives,
        and again after it leaves. When `::middle` leaves too, the base
        names nothing.
    */
    void
    testCloserDeclarationComesAndGoes()
    {
        Walk walk(
            "struct middle {};\n"
            "namespace lib {\n"
            "struct middle {};\n"
            "struct derived : middle {};\n"
            "}\n");
        for (std::string_view const name:
             {"::", "::middle", "lib", "lib::derived"})
        {
            walk.insert(name);
        }
        BOOST_TEST(walk.bases("lib::derived") == "::middle");
        walk.insert("lib::middle");
        BOOST_TEST(walk.bases("lib::derived") == "lib::middle");
        walk.erase("lib::middle");
        BOOST_TEST(walk.bases("lib::derived") == "::middle");
        walk.erase("::middle");
        BOOST_TEST(walk.bases("lib::derived") == "");
    }

    /*  A base written as an alias names what the alias names after each symbol that arrives.

        `lib::middle` arrives after `lib::alias`, written `middle`, and
        `lib::derived`, which derives from `lib::alias`, as the order of the
        hashed IDs allows. An index that took the symbols in the opposite
        order equals the one that took these steps.
    */
    void
    testChainOfNames()
    {
        Walk walk(
            "struct middle {};\n"
            "namespace lib {\n"
            "struct middle {};\n"
            "using alias = middle;\n"
            "struct derived : alias {};\n"
            "}\n");
        walk.insert("::");
        walk.insert("::middle");
        walk.insert("lib");
        walk.insert("lib::alias");
        BOOST_TEST(walk.target("lib::alias") == "::middle");
        walk.insert("lib::derived");
        BOOST_TEST(walk.target("lib::alias") == "::middle");
        BOOST_TEST(walk.bases("lib::derived") == "::middle");
        walk.insert("lib::middle");
        BOOST_TEST(walk.target("lib::alias") == "lib::middle");
        BOOST_TEST(walk.bases("lib::derived") == "lib::middle");

        std::vector<Symbol const*> symbols = symbolsOf(*walk.fixture.corpus);
        std::ranges::reverse(symbols);
        detail::NameIndex reversed;
        insertAll(reversed, symbols, *walk.fixture.corpus);
        BOOST_TEST(detail::NameIndexTestAccess::equal(reversed, walk.index));
    }

    /*  A lookup of names that name each other ends.

        The first base of `lib::R` is `lib::X`, and `lib::X` is an alias of
        `lib::R::inner`, a member a lookup of the bases of `lib::R` finds.
        No compiler accepts such a source, so the test builds one without the
        cycle, and then gives `lib::R` the base `lib::X` and `lib::X` the
        type `lib::R::inner`. `lib::B`, which is out of the cycle, stays a
        base of `lib::R`, and a member of it is found through `lib::R`. The
        answers are the same after a symbol nothing names arrives.
    */
    void
    testCycleOfNamesEnds()
    {
        Walk walk(
            "namespace lib {\n"
            "struct P2;\n"
            "struct P1 { using inner = P2; };\n"
            "struct P2 { using inner = P1; };\n"
            "struct B { using inner = P1; void only(); };\n"
            "struct R : P2, B {};\n"
            "using X = P1;\n"
            "struct Z {};\n"
            "}\n");
        auto const named = [](std::string text, SymbolID const& id)
        {
            NamedType type;
            type.Name->Identifier = std::move(text);
            type.Name->id = id;
            return Polymorphic<Type>(std::move(type));
        };
        Symbol& x = *walk.held.find("lib::X")->second;
        x.asTypedef().Type = named("lib::R::inner", SymbolID::invalid);
        Symbol& r = *walk.held.find("lib::R")->second;
        r.asRecord().Bases.front().Type = named("lib::X", x.id);
        for (std::string_view const name:
             {"::", "lib", "lib::P1", "lib::P1::inner", "lib::P2",
              "lib::P2::inner", "lib::B", "lib::B::inner", "lib::B::only",
              "lib::R"})
        {
            walk.insert(name);
        }
        BOOST_TEST(walk.bases("lib::R") == "lib::B");

        walk.insert("lib::X");
        std::string const bases = walk.bases("lib::R");
        BOOST_TEST(bases.ends_with("lib::B"));
        std::string const target = walk.target("lib::X");
        BOOST_TEST(!target.empty());
        Corpus const& corpus = *walk.fixture.corpus;
        Symbol const* const global = &corpus.globalNamespace();
        Symbol const* const only =
            resolveIn(corpus, walk.index, global, "lib::R::only");
        BOOST_TEST(only != nullptr);

        walk.insert("lib::Z");
        BOOST_TEST(walk.bases("lib::R") == bases);
        BOOST_TEST(walk.target("lib::X") == target);
    }

    /*  Run the tests of the suite. */
    void
    run()
    {
        testOrderDoesNotMatter();
        testCorpusIndexMatchesFresh();
        testEraseBase();
        testEraseAliasTarget();
        testEraseMember();
        testEraseOverloadSet();
        testCloserDeclarationArrives();
        testAliasNamedAsItsTarget();
        testShrinkToFit();
        testCloserDeclarationComesAndGoes();
        testChainOfNames();
        testCycleOfNamesEnds();
    }
};

TEST_SUITE(
    NameIndexTest,
    "clang.mrdocs.detail.Corpus.NameIndex");

} // mrdocs
