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
#include <mrdocs/detail/Corpus/VisibleMembersView.hpp>
#include <mrdocs/detail/Corpus/NameIndex.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include <test_suite/test_suite.hpp>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs {

using detail::CorpusLookupOperations;
using detail::ParsedRef;
using detail::ParsedRefComponent;
using detail::tagfile::TagfileIndex;

using Names = std::vector<std::string>;

static_assert(detail::VisibleMembersSource<CorpusLookupOperations>);
static_assert(detail::VisibleMembersSource<TagfileIndex>);
static_assert(!detail::VisibleMembersSource<Corpus>);
static_assert(!detail::VisibleMembersSource<detail::NameIndex>);

static_assert(std::ranges::forward_range<
    CorpusLookupOperations::VisibleMembersView const>);
static_assert(std::ranges::view<CorpusLookupOperations::VisibleMembersView>);
static_assert(std::ranges::common_range<CorpusLookupOperations::VisibleMembersView>);
static_assert(std::copyable<CorpusLookupOperations::VisibleMembersView>);
static_assert(std::ranges::forward_range<TagfileIndex::VisibleMembersView const>);
static_assert(std::ranges::view<TagfileIndex::VisibleMembersView>);
static_assert(std::ranges::common_range<TagfileIndex::VisibleMembersView>);
static_assert(std::copyable<TagfileIndex::VisibleMembersView>);

namespace {

/*  Whether `CorpusLookupOperations::visibleMembers` takes a component given as `Component`.
*/
template <class Component>
concept MembersTakes = requires(
    CorpusLookupOperations const& source,
    CorpusLookupOperations::Node const scope,
    Component&& component)
{
    source.visibleMembers(scope, std::forward<Component>(component));
};

// The view keeps the address of the component, so a temporary is refused
static_assert(MembersTakes<ParsedRefComponent&>);
static_assert(MembersTakes<ParsedRefComponent const&>);
static_assert(!MembersTakes<ParsedRefComponent>);
static_assert(!MembersTakes<ParsedRefComponent const>);

} // (anon)

/*  The walk of a name through a scope and its inline namespaces and unscoped enums, over a corpus and over a tagfile.

    Each test writes the expected candidates as a list of qualified names,
    in the order the walk gives them.
*/
struct VisibleMembersViewTest
{
    // The corpus of a source, with an index filled from its symbols
    struct Project
    {
        // The reporter of the build, set to `fatal` so the run is quiet
        report::Reporter reporter;
        // The scratch project with `input.cpp`
        std::optional<TestProject> project;
        // The corpus built from the project
        std::optional<Corpus> corpus;
        // The index of the symbols of the corpus
        detail::NameIndex index;
    };

    /*  Build the corpus of a source, with the members of a namespace in the order the source declares them, or by name. */
    static void
    build(
        Project& p,
        std::string_view const source,
        ConfigSchema::InlineNamespaceMembers const inlineMembers =
            ConfigSchema::InlineNamespaceMembers::Keep,
        ConfigSchema::SortSymbolBy const sortBy =
            ConfigSchema::SortSymbolBy::Location)
    {
        p.reporter.setMinimumLevel(report::Level::fatal);
        p.project.emplace(
            makeTestProject("mrdocs-members-view", {}, p.reporter));
        BOOST_TEST(files::writeFileText(
            files::appendPath(p.project->src.path(), "input.cpp"), source)
                .has_value());
        Config& config = p.project->config;
        config.useCppreferenceTagfile = false;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        config.inlineNamespaceMembers = inlineMembers;
        config.sortNamespaceMembersBy = sortBy;
        Expected<Corpus> corpus = Corpus::build(config, p.reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        p.corpus.emplace(*std::move(corpus));
        p.index.insert(p.corpus->globalNamespace(), *p.corpus);
        for (Symbol const& symbol: *p.corpus)
        {
            p.index.insert(symbol, *p.corpus);
        }
    }

    /*  Return the last component of a reference, parsed as the lookup parses it. */
    static ParsedRefComponent
    componentOf(std::string_view const text)
    {
        Expected<ParsedRef> ref = parse<ParsedRef>(text);
        BOOST_TEST(ref.has_value());
        MRDOCS_CHECK_OR(ref, {});
        return ref->Components.back();
    }

    /*  Return the qualified names of the candidates of a name in a scope of a corpus. */
    static Names
    candidates(
        Project const& p,
        std::string_view const scope,
        std::string_view const name)
    {
        Names result;
        CorpusLookupOperations const source(*p.corpus, p.index);
        Symbol const* const node = detail::findByQualifiedName(source, scope);
        BOOST_TEST(node != nullptr);
        ParsedRefComponent const component = componentOf(name);
        for (Symbol const* const member: source.visibleMembers(node, component))
        {
            result.push_back(detail::qualifiedName(source, member));
        }
        return result;
    }

    /*  Return the qualified names of nodes of a tagfile index. */
    static Names
    namesOf(
        TagfileIndex const& index,
        std::vector<TagfileIndex::Node> const& nodes)
    {
        Names result;
        for (TagfileIndex::Node const node: nodes)
        {
            result.push_back(detail::qualifiedName(index, node));
        }
        return result;
    }

    /*  Return the qualified names of the candidates of a name in a scope of a tagfile index. */
    static Names
    candidates(
        TagfileIndex const& index,
        std::string_view const scope,
        std::string_view const name)
    {
        std::vector<TagfileIndex::Node> found;
        ParsedRefComponent const component = componentOf(name);
        for (TagfileIndex::Node const member:
             index.visibleMembers(detail::findByQualifiedName(index, scope), component))
        {
            found.push_back(member);
        }
        return namesOf(index, found);
    }

    /*  Return the qualified names of the classes the bases of an entry name. */
    static Names
    basesOf(TagfileIndex const& index, std::string_view const name)
    {
        std::vector<TagfileIndex::Node> found;
        detail::LookupState<TagfileIndex::Node> state;
        for (detail::NodeAndText<TagfileIndex::Node> const& base:
             detail::cachedBaseClasses(index, state, detail::findByQualifiedName(index, name)))
        {
            if (base.node)
            {
                found.push_back(base.node);
            }
        }
        return namesOf(index, found);
    }

    /*  Return the text of a function a tagfile compound lists. */
    static std::string
    function(std::string_view const name)
    {
        return "<member kind=\"function\"><type>void</type><name>" +
            std::string(name) + "</name><anchorfile>lib.html</anchorfile>"
            "<anchor>" + std::string(name) + "</anchor>"
            "<arglist>()</arglist></member>\n";
    }

    /*  Return the text of a namespace compound with the text of its members. */
    static std::string
    scope(std::string_view const name, std::string_view const members)
    {
        return "<compound kind=\"namespace\"><name>" + std::string(name) +
            "</name><filename>lib.html</filename>\n" + std::string(members) +
            "</compound>\n";
    }

    /*  Return the text of a class compound with the text of its members. */
    static std::string
    record(std::string_view const name, std::string_view const members = {})
    {
        return "<compound kind=\"class\"><name>" + std::string(name) +
            "</name><filename>class.html</filename>\n" +
            std::string(members) + "</compound>\n";
    }

    /*  Insert the text of compounds into an index as one tagfile. */
    static void
    insert(TagfileIndex& index, std::string_view const compounds)
    {
        Expected<void> const added = index.insert(
            "<tagfile>\n" + std::string(compounds) + "</tagfile>\n",
            "https://lib.example/");
        BOOST_TEST(added.has_value());
    }

    /*  Return a tagfile with the inline namespaces `a`, `a::detail` and `b` of `lib`.

        A tagfile does not mark an inline namespace: the index takes one to
        be inline when the scope around it lists everything it holds. So
        each one holds a class, and `lib` lists `lib::detail` and the classes.
    */
    static std::string
    nestedTagfile(
        std::string_view const inLib,
        std::string_view const inA,
        std::string_view const inDetail,
        std::string_view const inB)
    {
        return
            scope("lib", std::string(inLib) +
                "<namespace>lib::a</namespace>"
                "<namespace>lib::b</namespace>"
                "<namespace>lib::detail</namespace>"
                "<class>lib::x</class><class>lib::y</class>"
                "<class>lib::z</class>") +
            scope("lib::a", std::string(inA) +
                "<namespace>lib::a::detail</namespace>"
                "<class>lib::a::x</class><class>lib::a::y</class>") +
            scope("lib::a::detail", std::string(inDetail) +
                "<class>lib::a::detail::y</class>") +
            scope("lib::b", std::string(inB) +
                "<class>lib::b::z</class>") +
            record("lib::a::x") +
            record("lib::a::detail::y") +
            record("lib::b::z");
    }

    // The scope comes first, then each inline namespace before the ones
    // inside it, and the ones after it in the scope around it last.
    void
    testNestedNamespaces()
    {
        Names const expected{
            "lib::g", "lib::a::g", "lib::a::detail::g", "lib::b::g"};
        // The source declares the namespaces in the order of their names
        for (ConfigSchema::SortSymbolBy const sortBy: {
                ConfigSchema::SortSymbolBy::Location,
                ConfigSchema::SortSymbolBy::Name})
        {
            Project p;
            build(p,
                "namespace lib {\n"
                "void g();\n"
                "inline namespace a {\n"
                "void g();\n"
                "inline namespace detail { void g(); }\n"
                "}\n"
                "inline namespace b { void g(); }\n"
                "}\n",
                ConfigSchema::InlineNamespaceMembers::Keep,
                sortBy);
            MRDOCS_CHECK_OR_CONTINUE(p.corpus);
            BOOST_TEST((candidates(p, "lib", "g") == expected));
            // A walk that starts inside stays inside
            BOOST_TEST((candidates(p, "lib::a", "g") ==
                Names{"lib::a::g", "lib::a::detail::g"}));
            BOOST_TEST((candidates(p, "lib::a::detail", "g") ==
                Names{"lib::a::detail::g"}));
        }

        TagfileIndex index;
        insert(index, nestedTagfile(
            function("g"), function("g"), function("g"), function("g")));
        BOOST_TEST((candidates(index, "lib", "g") == expected));
        BOOST_TEST((candidates(index, "lib::a", "g") ==
            Names{"lib::a::g", "lib::a::detail::g"}));
    }

    // The walk of a corpus gives one candidate per step, in the order of the
    // scopes, and ends after the last one.
    void
    testCorpusWalkSteps()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "void g();\n"
            "inline namespace a {\n"
            "void g();\n"
            "inline namespace detail { void g(); }\n"
            "}\n"
            "inline namespace b { void g(); }\n"
            "}\n");
        MRDOCS_CHECK_OR(p.corpus);
        CorpusLookupOperations const source(*p.corpus, p.index);
        Symbol const* const lib = detail::findByQualifiedName(source, "lib");
        BOOST_TEST(lib);
        MRDOCS_CHECK_OR(lib);
        ParsedRefComponent const component = componentOf("g");
        CorpusLookupOperations::VisibleMembersView const found =
            source.visibleMembers(lib, component);
        auto it = found.begin();
        for (std::string_view const name:
             {"lib::g", "lib::a::g", "lib::a::detail::g", "lib::b::g"})
        {
            BOOST_TEST(it != found.end());
            MRDOCS_CHECK_OR(it != found.end());
            BOOST_TEST(detail::qualifiedName(source, *it) == name);
            ++it;
        }
        BOOST_TEST(it == found.end());
    }

    // A scope with no candidate is read and passed over, between scopes
    // with candidates and at both ends of the walk.
    void
    testEmptyScopes()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "void other();\n"
            "inline namespace a {\n"
            "void other();\n"
            "inline namespace detail { void g(); }\n"
            "}\n"
            "inline namespace b { void other(); }\n"
            "inline namespace c { void g(); void other(); }\n"
            "}\n");
        MRDOCS_CHECK_OR(p.corpus);
        BOOST_TEST((candidates(p, "lib", "g") ==
            Names{"lib::a::detail::g", "lib::c::g"}));
        BOOST_TEST(candidates(p, "lib", "missing").empty());

        TagfileIndex index;
        insert(index, nestedTagfile({}, {}, function("g"), {}));
        BOOST_TEST((candidates(index, "lib", "g") ==
            Names{"lib::a::detail::g"}));
        BOOST_TEST(candidates(index, "lib", "missing").empty());
    }

    // An empty node gives no candidate.
    void
    testNoScope()
    {
        ParsedRefComponent const component = componentOf("g");
        TagfileIndex const index;
        TagfileIndex::Node const none;
        BOOST_TEST(index.visibleMembers(none, component).empty());

        Project p;
        build(p, "void g();\n");
        MRDOCS_CHECK_OR(p.corpus);
        CorpusLookupOperations const source(*p.corpus, p.index);
        BOOST_TEST(source.visibleMembers(nullptr, component).empty());
    }

    // The enumerators of an unscoped enum are found from the scope around
    // it, through the inline namespaces, and those of a scoped enum are not.
    void
    testUnscopedEnums()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "enum color { red };\n"
            "enum class mode { slow };\n"
            "inline namespace v1 { enum level { low, slow }; void red(); }\n"
            "}\n");
        MRDOCS_CHECK_OR(p.corpus);
        BOOST_TEST((candidates(p, "lib", "red") ==
            Names{"lib::v1::red", "lib::color::red"}));
        BOOST_TEST((candidates(p, "lib", "slow") ==
            Names{"lib::v1::level::slow"}));

        TagfileIndex index;
        insert(index, scope("lib",
            "<member kind=\"enumeration\"><type></type><name>color</name>"
            "<anchorfile>lib.html</anchorfile><anchor>e1</anchor>"
            "<arglist></arglist></member>\n"
            "<member kind=\"enumvalue\"><name>red</name>"
            "<anchorfile>lib.html</anchorfile><anchor>e1a1</anchor>"
            "<arglist></arglist></member>\n"));
        BOOST_TEST((candidates(index, "lib", "red") ==
            Names{"lib::color::red"}));
    }

    // A conversion type finds the conversion functions of the scope, in
    // listed order, and passes over the other members.
    void
    testConversionFunctions()
    {
        Project p;
        build(p,
            "struct box {\n"
            "void f();\n"
            "operator bool() const;\n"
            "enum color { red };\n"
            "operator int() const;\n"
            "};\n");
        MRDOCS_CHECK_OR(p.corpus);
        Names const expected{"box::operator bool", "box::operator int"};
        BOOST_TEST((candidates(p, "box", "operator bool") == expected));

        TagfileIndex index;
        insert(index, record("box",
            function("f") + function("operator bool") + function("g") +
            function("operator int") + function("h")));
        BOOST_TEST((candidates(index, "box", "operator bool") == expected));
        BOOST_TEST((candidates(index, "box", "f") == Names{"box::f"}));
    }

    // The members moved out of an inline namespace are read in the scope
    // around it, and the corpus has no inline namespace to read.
    void
    testMovedNamespace()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "void g();\n"
            "inline namespace v2 {\n"
            "void h();\n"
            "enum color { red };\n"
            "inline namespace abi { void k(); }\n"
            "}\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Move);
        MRDOCS_CHECK_OR(p.corpus);
        BOOST_TEST((candidates(p, "lib", "h") == Names{"lib::h"}));
        BOOST_TEST((candidates(p, "lib", "k") == Names{"lib::k"}));
        BOOST_TEST((candidates(p, "lib", "red") == Names{"lib::color::red"}));

        CorpusLookupOperations const source(*p.corpus, p.index);
        BOOST_TEST(!detail::findByQualifiedName(source, "lib::v2"));
        BOOST_TEST(!detail::findByQualifiedName(source, "lib::abi"));
    }

    // With the members of an inline namespace copied to the scopes around
    // it, `lib` lists `v2`, `abi` and the enum `color`, and `v2` lists the
    // last two again. The walk enters each of them once, from the scope
    // that reaches it first, and ends.
    void
    testCopiedMembers()
    {
        // Sorted by name, `abi` comes before `v2` and after `a2`, so the
        // walk reaches the inner namespace first or the outer one
        for (std::string_view const outer: {"v2", "a2"})
        {
            Project p;
            std::string const name(outer);
            build(p,
                "namespace lib {\n"
                "inline namespace " + name + " {\n"
                "enum color { red };\n"
                "inline namespace abi { enum level { low }; }\n"
                "}\n"
                "}\n",
                ConfigSchema::InlineNamespaceMembers::Copy,
                ConfigSchema::SortSymbolBy::Name);
            MRDOCS_CHECK_OR_CONTINUE(p.corpus);
            CorpusLookupOperations const source(*p.corpus, p.index);
            Symbol const* const lib = detail::findByQualifiedName(source, "lib");
            BOOST_TEST(lib);
            MRDOCS_CHECK_OR_CONTINUE(lib);
            Names listed;
            for (detail::ScopeMembers::Entry const& entry:
                 p.index.scopeMembers(lib->id)->transparent)
            {
                listed.push_back(entry.symbol->Name);
            }
            BOOST_TEST((listed == (outer == "v2"
                ? Names{"abi", "v2", "color", "level"}
                : Names{"a2", "abi", "color", "level"})));
            BOOST_TEST((candidates(p, "lib", "red") ==
                Names{"lib::" + name + "::color::red"}));
            BOOST_TEST((candidates(p, "lib", "low") ==
                Names{"lib::" + name + "::abi::level::low"}));
            BOOST_TEST(candidates(p, "lib", "missing").empty());
            BOOST_TEST((candidates(p, "lib::" + name, "low") ==
                Names{"lib::" + name + "::abi::level::low"}));
        }
    }

    // A scope gives its transparent members one after another. A plain
    // namespace is none, so a walk from the global namespace does not enter
    // it, nor the inline namespace inside it.
    void
    testNextTransparent()
    {
        Project p;
        build(p,
            "inline namespace v1 {\n"
            "enum color { red };\n"
            "inline namespace abi { void g(); }\n"
            "}\n"
            "namespace plain { inline namespace inner { void g(); } }\n");
        MRDOCS_CHECK_OR(p.corpus);
        CorpusLookupOperations const source(*p.corpus, p.index);
        auto const named = [&](std::string_view const name)
        {
            Symbol const* const found = detail::findByQualifiedName(source, name);
            BOOST_TEST(found != nullptr);
            return found;
        };
        Symbol const* const global = source.global();
        Symbol const* const v1 = named("v1");
        Symbol const* const color = named("v1::color");
        Symbol const* const abi = named("v1::abi");
        Symbol const* const plain = named("plain");
        Symbol const* const inner = named("plain::inner");
        MRDOCS_CHECK_OR(v1 && color && abi && plain && inner);
        BOOST_TEST(source.nextTransparent(global, nullptr) == v1);
        BOOST_TEST(source.nextTransparent(global, v1) == nullptr);
        BOOST_TEST(source.nextTransparent(plain, nullptr) == inner);
        Symbol const* const first = source.nextTransparent(v1, nullptr);
        Symbol const* const second = source.nextTransparent(v1, first);
        bool const both = (first == abi && second == color) ||
            (first == color && second == abi);
        BOOST_TEST(both);
        BOOST_TEST(source.nextTransparent(v1, second) == nullptr);
        ParsedRefComponent const component = componentOf("g");
        Names found;
        for (Symbol const* const g: source.visibleMembers(global, component))
        {
            found.push_back(detail::qualifiedName(source, g));
        }
        BOOST_TEST((found == Names{"v1::abi::g"}));

        // The tagfile lists no inline namespace in the global one, so a walk
        // from there enters none, and `lib::plain` is not entered from `lib`
        TagfileIndex index;
        insert(index,
            nestedTagfile({}, {}, function("g"), {}) +
            scope("lib::plain", function("g")));
        using Node = TagfileIndex::Node;
        Node const none;
        Node const root = index.global();
        Node const lib = detail::findByQualifiedName(index, "lib");
        Node const a = detail::findByQualifiedName(index, "lib::a");
        Node const inside = detail::findByQualifiedName(index, "lib::a::detail");
        Node const b = detail::findByQualifiedName(index, "lib::b");
        BOOST_TEST(!index.nextTransparent(root, none));
        BOOST_TEST(index.nextTransparent(lib, none) == a);
        BOOST_TEST(index.nextTransparent(lib, a) == b);
        BOOST_TEST(!index.nextTransparent(lib, b));
        BOOST_TEST(index.nextTransparent(a, none) == inside);
        BOOST_TEST(!index.nextTransparent(a, inside));
        BOOST_TEST((candidates(index, "lib", "g") ==
            Names{"lib::a::detail::g"}));
    }

    // The functions of nested inline namespaces, copied to the scopes
    // around them: each scope gives what it lists, copies included, and
    // `lib::v2::abi`, which `lib` and `lib::v2` list, is entered once.
    void
    testCopiedOrder()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "inline namespace v2 {\n"
            "void g(int);\n"
            "inline namespace abi { void g(char); }\n"
            "}\n"
            "inline namespace v1 { void g(long); }\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Copy);
        MRDOCS_CHECK_OR(p.corpus);
        BOOST_TEST((candidates(p, "lib", "g") == Names{
            // the list of `lib`
            "lib::v2::g", "lib::v2::abi::g", "lib::v1::g",
            // the list of `lib::v2`
            "lib::v2::g", "lib::v2::abi::g",
            // the lists of `lib::v2::abi` and `lib::v1`
            "lib::v2::abi::g", "lib::v1::g"}));
    }

    /*  Change the member lists of a namespace of a project, and fill the index again. */
    static void
    changeMembers(
        Project& p,
        std::string_view const name,
        std::function<void(NamespaceTranche&)> const& change)
    {
        CorpusLookupOperations const source(*p.corpus, p.index);
        Symbol const* const scope = detail::findByQualifiedName(source, name);
        BOOST_TEST(scope != nullptr);
        MRDOCS_CHECK_OR(scope);
        SymbolID const id = scope->id;
        bool const changed = p.corpus->modify<NamespaceSymbol>(id,
            [&](NamespaceSymbol& symbol) { change(symbol.Members); });
        BOOST_TEST(changed);
        p.index = detail::NameIndex();
        p.index.insert(p.corpus->globalNamespace(), *p.corpus);
        for (Symbol const& symbol: *p.corpus)
        {
            p.index.insert(symbol, *p.corpus);
        }
    }

    // A transform can remove a member from the list of one scope while the
    // scopes around it still list the member. The walk enters the member
    // from the first scope it reaches that lists it.
    void
    testRemovedFromOneList()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "inline namespace v1 {\n"
            "enum color { red };\n"
            "void h();\n"
            "inline namespace abi { enum level { low }; }\n"
            "}\n"
            "}\n",
            ConfigSchema::InlineNamespaceMembers::Copy);
        MRDOCS_CHECK_OR(p.corpus);
        auto const found = [&](std::string_view const name)
        {
            return p.corpus->lookup(name).has_value();
        };
        BOOST_TEST((candidates(p, "lib", "red") ==
            Names{"lib::v1::color::red"}));
        BOOST_TEST(found("lib::red"));

        // `lib` still lists `color`
        changeMembers(p, "lib::v1",
            [](NamespaceTranche& members) { members.Enums.clear(); });
        BOOST_TEST((candidates(p, "lib", "red") ==
            Names{"lib::v1::color::red"}));
        BOOST_TEST(candidates(p, "lib::v1", "red").empty());
        BOOST_TEST(found("lib::red"));
        BOOST_TEST(!found("lib::v1::red"));

        // `lib` and `v1` still list `level`, which `abi` declares
        changeMembers(p, "lib::v1::abi",
            [](NamespaceTranche& members) { members.Enums.clear(); });
        BOOST_TEST((candidates(p, "lib", "low") ==
            Names{"lib::v1::abi::level::low"}));
        BOOST_TEST(found("lib::low"));
    }

    // A transform can write any ID in a member list, such as an enum of
    // another namespace, or the scope around in the list of the scope
    // inside it. The walk enters each scope once and ends.
    void
    testWrittenLists()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "void g();\n"
            "inline namespace v1 {\n"
            "void g();\n"
            "inline namespace abi { void g(); }\n"
            "}\n"
            "}\n"
            "namespace other { enum color { red }; }\n");
        MRDOCS_CHECK_OR(p.corpus);
        CorpusLookupOperations const source(*p.corpus, p.index);
        Symbol const* const color = detail::findByQualifiedName(source, "other::color");
        Symbol const* const v1 = detail::findByQualifiedName(source, "lib::v1");
        BOOST_TEST(color);
        BOOST_TEST(v1);
        MRDOCS_CHECK_OR(color && v1);
        SymbolID const colorID = color->id;
        SymbolID const v1ID = v1->id;
        changeMembers(p, "lib::v1::abi", [&](NamespaceTranche& members)
        {
            members.Enums.push_back(colorID);
            members.Namespaces.push_back(v1ID);
        });
        BOOST_TEST((candidates(p, "lib", "red") ==
            Names{"other::color::red"}));
        BOOST_TEST((candidates(p, "lib", "g") ==
            Names{"lib::g", "lib::v1::g", "lib::v1::abi::g"}));
        BOOST_TEST((candidates(p, "lib::v1::abi", "g") ==
            Names{"lib::v1::abi::g", "lib::v1::g"}));
    }

    // A transform can list a member twice in one scope. The walk enters it
    // once, at its first place, and ends.
    void
    testListedTwice()
    {
        Project p;
        build(p,
            "namespace lib {\n"
            "inline namespace v1 { void g(); }\n"
            "enum color { red };\n"
            "inline namespace v2 { void g(); }\n"
            "}\n");
        MRDOCS_CHECK_OR(p.corpus);
        CorpusLookupOperations const source(*p.corpus, p.index);
        Symbol const* const v1 = detail::findByQualifiedName(source, "lib::v1");
        Symbol const* const color = detail::findByQualifiedName(source, "lib::color");
        BOOST_TEST(v1);
        BOOST_TEST(color);
        MRDOCS_CHECK_OR(v1 && color);
        SymbolID const v1ID = v1->id;
        SymbolID const colorID = color->id;
        changeMembers(p, "lib", [&](NamespaceTranche& members)
        {
            members.Namespaces.push_back(v1ID);
            members.Enums.push_back(colorID);
        });
        BOOST_TEST((candidates(p, "lib", "g") ==
            Names{"lib::v1::g", "lib::v2::g"}));
        BOOST_TEST((candidates(p, "lib", "red") ==
            Names{"lib::color::red"}));
    }

    // A derived class lists the enums of its base by reference, and the
    // walk goes on in the derived class after each of them.
    void
    testInheritedEnums()
    {
        Project p;
        build(p,
            "struct base { enum e1 { a }; enum e2 { b }; };\n"
            "struct derived : base { enum e3 { c }; };\n");
        MRDOCS_CHECK_OR(p.corpus);
        BOOST_TEST((candidates(p, "derived", "a") == Names{"base::e1::a"}));
        BOOST_TEST((candidates(p, "derived", "b") == Names{"base::e2::b"}));
        BOOST_TEST((candidates(p, "derived", "c") ==
            Names{"derived::e3::c"}));
    }

    // A copy of the view walks on its own, and a second pass gives the same
    // candidates.
    void
    testPasses()
    {
        TagfileIndex index;
        insert(index, nestedTagfile(
            function("g"), {}, function("g"), function("g")));
        TagfileIndex::Node const lib = detail::findByQualifiedName(index, "lib");
        ParsedRefComponent const component = componentOf("g");
        auto const found = index.visibleMembers(lib, component);

        auto it = found.begin();
        auto const first = it++;
        BOOST_TEST(first == found.begin());
        BOOST_TEST(first != it);
        BOOST_TEST((namesOf(index, {*first, *it}) ==
            Names{"lib::g", "lib::a::detail::g"}));

        auto const copy = found;
        BOOST_TEST(std::ranges::distance(copy) == 3);
        BOOST_TEST(std::ranges::equal(found, copy));
    }

    // A primary template with a specialization after it is picked in `lib`,
    // whatever `lib::v1` holds. With no specialization in `lib`, the members
    // of `lib::v1` count too, and a class `lib::v1::box` that is no template
    // leaves no primary template to pick.
    void
    testPrimaryTemplateStopsInItsScope()
    {
        std::string const templ = "<templarg>class T</templarg>";
        std::string const versions =
            scope("lib",
                "<namespace>lib::v1</namespace><class>lib::c</class>") +
            scope("lib::v1", "<class>lib::v1::c</class>") +
            record("lib::v1::c") + record("lib::box", templ);
        std::string const specialization = record("lib::box&lt; int &gt;");
        std::string const other = record("lib::v1::box");
        auto const primaryIn = [](std::string const& compounds)
        {
            TagfileIndex index;
            insert(index, compounds);
            detail::LookupState<TagfileIndex::Node> state;
            TagfileIndex::Node const found = detail::primaryTemplateEntry(
                index, state, detail::findByQualifiedName(index, "lib"),
                componentOf("box"));
            return found ? detail::qualifiedName(index, found) : std::string();
        };
        BOOST_TEST(primaryIn(versions) == "lib::box");
        BOOST_TEST(primaryIn(versions + specialization) == "lib::box");
        BOOST_TEST(primaryIn(versions + specialization + other) == "lib::box");
        BOOST_TEST(primaryIn(versions + other) == "");
    }

    // The base `box` of `lib::derived` names the class of that name that
    // arrives in a scope its lookup reads, the first time in the inline
    // namespace `lib::v1`, and the second time in `lib`, which comes first.
    void
    testArrivalInACloserScope()
    {
        std::string const versions =
            scope("lib",
                "<namespace>lib::v1</namespace><class>lib::c</class>") +
            scope("lib::v1", "<class>lib::v1::c</class>") +
            record("lib::v1::c");
        TagfileIndex index;
        insert(index, versions + record("box") +
            record("lib::derived", "<base>box</base>"));
        auto const baseName = [&]
        {
            return basesOf(index, "lib::derived");
        };
        BOOST_TEST((baseName() == Names{"box"}));
        insert(index, record("lib::v1::box"));
        BOOST_TEST((baseName() == Names{"lib::v1::box"}));
        insert(index, record("lib::box"));
        BOOST_TEST((baseName() == Names{"lib::box"}));
    }

    // Two tagfiles that show one namespace to be inline make a lookup look
    // through it once.
    void
    testInlineNamespaceInTwoTagfiles()
    {
        std::string const versions =
            scope("lib",
                "<namespace>lib::v1</namespace><class>lib::c</class>") +
            scope("lib::v1", "<class>lib::v1::c</class>") +
            record("lib::v1::c");
        TagfileIndex index;
        insert(index, versions);
        BOOST_TEST((candidates(index, "lib", "c") == Names{"lib::v1::c"}));
        insert(index, versions);
        BOOST_TEST((candidates(index, "lib", "c") == Names{"lib::v1::c"}));
    }

    // The first tagfile with the compound of a class decides its bases, even
    // when it lists none.
    void
    testFirstCompoundDecidesBases()
    {
        std::string const without = record("lib::b") + record("lib::w");
        std::string const with =
            record("lib::w", "<base>lib::b</base>");
        TagfileIndex index;
        insert(index, without);
        insert(index, with);
        BOOST_TEST(basesOf(index, "lib::w").empty());

        TagfileIndex reversed;
        insert(reversed, with);
        insert(reversed, without);
        BOOST_TEST((basesOf(reversed, "lib::w") == Names{"lib::b"}));
    }

    // A scope known only from the name of a class in it is a specialization
    // once a later tagfile lists its compound.
    void
    testImpliedScopeBecomesSpecialization()
    {
        TagfileIndex index;
        insert(index, record("lib::box&lt; int &gt;::inner"));
        insert(index, record("lib::box", "<templarg>class T</templarg>") +
            record("lib::box&lt; int &gt;"));
        TagfileIndex::Node const box = detail::findByQualifiedName(index, "lib::box<int>");
        BOOST_TEST(box);
        BOOST_TEST(index.templ(box).primary);
    }

    // Two iterators are equal at one member and differ at two members of
    // one scope.
    void
    testIteratorEquality()
    {
        TagfileIndex index;
        insert(index, scope("lib", function("f")) +
            record("lib::f"));
        ParsedRefComponent const component = componentOf("f");
        TagfileIndex::VisibleMembersView const view =
            index.visibleMembers(detail::findByQualifiedName(index, "lib"), component);
        auto const first = view.begin();
        auto second = first;
        BOOST_TEST(second == first);
        ++second;
        BOOST_TEST(second != first);
        BOOST_TEST(second != view.end());
        ++second;
        BOOST_TEST(second == view.end());
    }

    // The base `box` of `lib::derived` is the template of `lib`, whether the
    // tagfile that lists another `box` in the inline namespace `lib::v1` is
    // read before or after it.
    void
    testScopeBeforeInlineNamespace()
    {
        std::string const templ = "<templarg>class T</templarg>";
        std::string const first =
            scope("lib",
                "<namespace>lib::v1</namespace><class>lib::c</class>") +
            scope("lib::v1", "<class>lib::v1::c</class>") +
            record("lib::v1::c") + record("lib::box", templ) +
            record("lib::box&lt; int &gt;") +
            record("lib::derived", "<base>box</base>");
        std::string const second = record("lib::v1::box", templ);
        for (bool const reversed: {false, true})
        {
            TagfileIndex index;
            insert(index, reversed ? second : first);
            insert(index, reversed ? first : second);
            Names const bases = basesOf(index, "lib::derived");
            BOOST_TEST((bases == Names{"lib::box"}));
        }
    }

    void
    run()
    {
        testNestedNamespaces();
        testCorpusWalkSteps();
        testEmptyScopes();
        testNoScope();
        testUnscopedEnums();
        testConversionFunctions();
        testMovedNamespace();
        testCopiedMembers();
        testNextTransparent();
        testCopiedOrder();
        testRemovedFromOneList();
        testWrittenLists();
        testListedTwice();
        testInheritedEnums();
        testPasses();
        testPrimaryTemplateStopsInItsScope();
        testArrivalInACloserScope();
        testScopeBeforeInlineNamespace();
        testInlineNamespaceInTwoTagfiles();
        testFirstCompoundDecidesBases();
        testImpliedScopeBecomesSpecialization();
        testIteratorEquality();
    }
};

TEST_SUITE(
    VisibleMembersViewTest,
    "clang.mrdocs.detail.Corpus.VisibleMembersView");

} // mrdocs
