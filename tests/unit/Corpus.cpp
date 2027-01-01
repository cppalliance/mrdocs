//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Corpus.hpp>
#include "TestProject.hpp"
#include <mrdocs/detail/Corpus/SymbolSet.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Filesystem/Glob.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs {

/*  The unit tests of `Corpus`: each builds a corpus from a scratch project
    with `Corpus::build` and reads the result back.
*/
struct CorpusTest
{
    /*  The symbol `reference` names inside `scope`, or null when nothing has the name.

        `find(corpus, "lib", "widget::show")` looks for `show` in `lib::widget`.
    */
    static Symbol const*
    find(Corpus& corpus, std::string_view scope, std::string_view reference)
    {
        Expected<Symbol const&> const context =
            corpus.lookup(SymbolID::global, scope);
        BOOST_TEST(context.has_value());
        MRDOCS_CHECK_OR(context, nullptr);
        Expected<Symbol const&> const found =
            corpus.lookup(context->id, reference);
        return found ? &*found : nullptr;
    }

    /*  A lookup steps into a using-declaration of an enumeration: `SE::s2` and `other::SE::s2` are one symbol. */
    void
    testUsingDeclarationOfEnum()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-corpus-using-enum", {}, reporter);
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"),
            "namespace lib {\n"
            "namespace other {\n"
            "enum class SE { s1, s2 };\n"
            "}\n"
            "using other::SE;\n"
            "}\n").has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        BOOST_TEST(find(*corpus, "lib", "other::SE::s2") != nullptr);
        BOOST_TEST(find(*corpus, "lib", "SE::s2") ==
                   find(*corpus, "lib", "other::SE::s2"));
    }

    /*  A tagfile the corpus cannot read, truncated or missing, stops the build. */
    void
    testUnreadableTagfile()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-corpus-bad-tagfile", {}, reporter);
        std::string const root(project.src.path());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        std::string const truncated = files::appendPath(root, "bad.tag");
        BOOST_TEST(files::writeFileText(
            truncated, "<tagfile><compound").has_value());
        config.inputTagfiles = {
            PathMapEntry{files::makePosixStyle(truncated), "https://lib.example/"}};
        BOOST_TEST(!Corpus::build(config, reporter));
        std::string const missing = files::appendPath(root, "missing.tag");
        config.inputTagfiles = {
            PathMapEntry{files::makePosixStyle(missing), "https://lib.example/"}};
        BOOST_TEST(!Corpus::build(config, reporter));
    }

    /*  A see-below symbol that a tagfile lists too is the reference itself, and `tagfileURL` still gives the tagfile page. */
    void
    testTagfileURLOfSeeBelowSymbol()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-corpus-see-below-url", {}, reporter);
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"),
            "namespace sb {\n"
            "/** A class. @seebelow */\n"
            "struct thing {};\n"
            "}\n").has_value());
        std::string const tagfile = files::appendPath(root, "ext.tag");
        BOOST_TEST(files::writeFileText(
            tagfile,
            "<tagfile><compound kind=\"struct\">"
            "<name>sb::thing</name><filename>thing.html</filename>"
            "</compound></tagfile>").has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        config.inputTagfiles = {PathMapEntry{
            files::makePosixStyle(tagfile), "https://ext.example/"}};
        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        Expected<Corpus::Resolved> const res = corpus->resolve("sb::thing");
        BOOST_TEST(res.has_value());
        MRDOCS_CHECK_OR(res);
        BOOST_TEST(!res->fromTagfile());
        BOOST_TEST(
            res->tagfileURL().value_or("") ==
            "https://ext.example/thing.html");
    }

    /*  A comment links to the tagfile page of a dependency, and not to the one of a hidden symbol.

        The tagfile lists both, and `impl` is implementation-defined.
    */
    void
    testLinksOfComments()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-corpus-comment-links", {}, reporter);
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"),
            "namespace ext { struct thing {}; }\n"
            "/// A namespace.\n"
            "namespace impl {}\n"
            "/** @ref ext::thing */\n"
            "void linked(ext::thing);\n"
            "/** @ref impl */\n"
            "void unlinked();\n").has_value());
        std::string const tagfile = files::appendPath(root, "ext.tag");
        BOOST_TEST(files::writeFileText(
            tagfile,
            "<tagfile><compound kind=\"struct\">"
            "<name>ext::thing</name><filename>thing.html</filename>"
            "</compound><compound kind=\"namespace\">"
            "<name>impl</name><filename>hidden.html</filename>"
            "</compound></tagfile>").has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        config.excludeSymbols = {SymbolGlobPattern::create("ext::**").value()};
        config.implementationDefined = {
            SymbolGlobPattern::create("impl").value()};
        config.inputTagfiles = {PathMapEntry{
            files::makePosixStyle(tagfile), "https://ext.example/"}};
        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        std::vector<std::string> links;
        for (std::string_view const name : {"linked", "unlinked"})
        {
            Symbol const& symbol = corpus->lookup(name).value();
            BOOST_TEST(symbol.doc.has_value());
            MRDOCS_CHECK_OR_CONTINUE(symbol.doc);
            DocComment doc = *symbol.doc;
            bottomUpTraverse(doc, [&](auto& node)
            {
                if constexpr (requires { node.href; })
                {
                    links.push_back(node.href);
                }
            });
        }
        BOOST_TEST((links ==
            std::vector<std::string>{"https://ext.example/thing.html"}));
    }

    /*  A corpus built from `namespace lib { class widget {}; }`, with the ID of `lib::widget`. */
    struct WidgetCorpus
    {
        // The corpus of the project
        Corpus corpus;
        // The ID of `lib::widget`
        SymbolID widgetId;
    };

    /*  Build the corpus of `namespace lib { class widget {}; }` and find `lib::widget` in it.

        `name` is the prefix of the scratch directory of the project.
    */
    static Expected<WidgetCorpus>
    buildWidget(report::Reporter& reporter, std::string_view name)
    {
        TestProject project = makeTestProject(name, {}, reporter);
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"),
            "namespace lib {\n"
            "class widget {};\n"
            "}\n").has_value());
        project.config.useCppreferenceTagfile = false;
        MRDOCS_TRY(Corpus corpus, Corpus::build(project.config, reporter));
        Symbol const* const widget = find(corpus, "lib", "widget");
        MRDOCS_CHECK(widget, "the corpus has no lib::widget");
        SymbolID const widgetId = widget->id;
        return WidgetCorpus{std::move(corpus), widgetId};
    }

    /*  `find` gives an iterator, and `get` a symbol or nothing. The iterator of the global namespace comes before `begin()`. */
    void
    testFindAndGet()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<WidgetCorpus> built = buildWidget(reporter, "mrdocs-corpus-find-get");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = built->corpus;
        SymbolID const widgetId = built->widgetId;
        Optional<Symbol const&> const widgetSymbol = corpus.get(widgetId);
        Corpus const& constCorpus = corpus;

        Expected<Symbol const&> const libSymbol =
            corpus.lookup(SymbolID::global, "lib");
        BOOST_TEST(widgetSymbol.has_value());
        BOOST_TEST(libSymbol.has_value());
        MRDOCS_CHECK_OR(widgetSymbol);
        MRDOCS_CHECK_OR(libSymbol);
        SymbolID const libId = libSymbol->id;
        SymbolID const missingId = SymbolID::invalid;

        Corpus::iterator const widgetIt = corpus.find(widgetId);
        MRDOCS_CHECK_OR(widgetIt != corpus.end());
        BOOST_TEST(&*widgetIt == &*widgetSymbol);
        BOOST_TEST((corpus.find(missingId) == corpus.end()));
        BOOST_TEST(corpus.exists(widgetId));
        BOOST_TEST(!corpus.exists(missingId));

        // From the iterator of a symbol, a loop visits it and the ones after it
        std::ptrdiff_t const before = std::distance(corpus.begin(), widgetIt);
        std::ptrdiff_t const after = std::distance(widgetIt, corpus.end());
        BOOST_TEST(before + after ==
            static_cast<std::ptrdiff_t>(corpus.size()));
        Corpus::iterator global = corpus.find(SymbolID::global);
        BOOST_TEST(&*global == &corpus.globalNamespace());
        BOOST_TEST((++global == corpus.begin()));

        BOOST_TEST(corpus.get(widgetId).has_value());
        BOOST_TEST(&*corpus.get(widgetId) == &*widgetSymbol);
        BOOST_TEST(constCorpus.get(widgetId).has_value());
        BOOST_TEST(&*constCorpus.get(widgetId) == &*widgetSymbol);
        BOOST_TEST(!corpus.get(missingId).has_value());
        BOOST_TEST(!constCorpus.get(missingId).has_value());

        BOOST_TEST(corpus.get<RecordSymbol>(widgetId).has_value());
        BOOST_TEST(&*corpus.get<RecordSymbol>(widgetId) == &*widgetSymbol);
        BOOST_TEST(constCorpus.get<RecordSymbol>(widgetId).has_value());
        BOOST_TEST(&*constCorpus.get<RecordSymbol>(widgetId) == &*widgetSymbol);
        BOOST_TEST(!corpus.get<RecordSymbol>(libId).has_value());
        BOOST_TEST(!constCorpus.get<RecordSymbol>(libId).has_value());
        BOOST_TEST(!corpus.get<RecordSymbol>(missingId).has_value());
        BOOST_TEST(!constCorpus.get<RecordSymbol>(missingId).has_value());
        BOOST_TEST(corpus.get<NamespaceSymbol>(libId).has_value());
    }

    /*  `insert` adds a copy or a moved symbol, and `extract` of an unheld ID is null. */
    void
    testInsertAndExtract()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<WidgetCorpus> built = buildWidget(reporter, "mrdocs-corpus-insert-extract");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = built->corpus;
        SymbolID const widgetId = built->widgetId;
        Optional<Symbol const&> const widgetSymbol = corpus.get(widgetId);

        BOOST_TEST(widgetSymbol.has_value());
        MRDOCS_CHECK_OR(widgetSymbol);
        std::size_t const size = corpus.size();

        // An ID the corpus does not hold gives a null symbol and changes
        // nothing.
        SymbolID const unheldId =
            SymbolID::createFromString("mrdocs-unit-test-unheld");
        Polymorphic<Symbol> const missing = corpus.extract(unheldId);
        BOOST_TEST(isNull(missing));
        BOOST_TEST(corpus.size() == size);

        // Copy of a Polymorphic<Symbol>: the caller keeps its symbol and
        // the corpus holds another object with the same ID.
        Polymorphic<Symbol> held = corpus.extract(widgetId);
        BOOST_TEST(!isNull(held));
        MRDOCS_CHECK_OR(!isNull(held));
        BOOST_TEST(!corpus.exists(widgetId));
        BOOST_TEST(find(corpus, "lib", "widget") == nullptr);
        BOOST_TEST(corpus.insert(held));
        BOOST_TEST(!isNull(held));
        Optional<Symbol const&> const copied = corpus.get(widgetId);
        BOOST_TEST(copied.has_value());
        BOOST_TEST(&*copied != &*held);
        BOOST_TEST(find(corpus, "lib", "widget") == &*copied);
        BOOST_TEST(corpus.size() == size);

        // A symbol with an ID the corpus holds is not added.
        BOOST_TEST(!corpus.insert(held));
        BOOST_TEST(&*corpus.get(widgetId) == &*copied);
        BOOST_TEST(corpus.size() == size);

        // A null symbol is not added.
        BOOST_TEST(!corpus.insert(nullOf<Polymorphic<Symbol>>()));
        BOOST_TEST(corpus.size() == size);

        // Move of a Polymorphic<Symbol>: the corpus holds the same object.
        held = corpus.extract(widgetId);
        MRDOCS_CHECK_OR(!isNull(held));
        Symbol const* const moving = &*held;
        BOOST_TEST(corpus.insert(std::move(held)));
        BOOST_TEST(&*corpus.get(widgetId) == moving);
        BOOST_TEST(find(corpus, "lib", "widget") == moving);

        // Copy of a derived symbol.
        held = corpus.extract(widgetId);
        MRDOCS_CHECK_OR(!isNull(held));
        RecordSymbol const record = cast<RecordSymbol>(held);
        BOOST_TEST(corpus.insert(record));
        BOOST_TEST(corpus.get<RecordSymbol>(widgetId).has_value());
        BOOST_TEST(&*corpus.get<RecordSymbol>(widgetId) != &record);
        BOOST_TEST(find(corpus, "lib", "widget") == &*corpus.get(widgetId));

        // Move of a derived symbol.
        held = corpus.extract(widgetId);
        MRDOCS_CHECK_OR(!isNull(held));
        RecordSymbol moved = std::move(cast<RecordSymbol>(held));
        BOOST_TEST(corpus.insert(std::move(moved)));
        Optional<RecordSymbol const&> const inserted =
            corpus.get<RecordSymbol>(widgetId);
        BOOST_TEST(inserted.has_value());
        MRDOCS_CHECK_OR(inserted);
        BOOST_TEST(inserted->Name == "widget");
        BOOST_TEST(find(corpus, "lib", "widget") == &*inserted);
        BOOST_TEST(corpus.size() == size);
    }

    /*  The global namespace is always in the corpus, and is not one of its symbols.

        `find`, `get` and `exists` give it. No loop visits it, `extract`
        gives nothing for its ID, and no symbol can take that ID. `modify`
        changes it and its members in the name index, but not its ID.
    */
    void
    testGlobalNamespace()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<WidgetCorpus> built =
            buildWidget(reporter, "mrdocs-corpus-global");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = built->corpus;
        SymbolID const widgetId = built->widgetId;
        NamespaceSymbol const& global = corpus.globalNamespace();
        std::size_t const size = corpus.size();

        BOOST_TEST(&*corpus.get(SymbolID::global) == &global);
        BOOST_TEST(&*corpus.get<NamespaceSymbol>(SymbolID::global) == &global);
        BOOST_TEST(corpus.exists(SymbolID::global));
        BOOST_TEST(std::ranges::none_of(corpus, [](Symbol const& symbol)
            { return symbol.id == SymbolID::global; }));

        BOOST_TEST(isNull(corpus.extract(SymbolID::global)));
        BOOST_TEST(isNull(corpus.extract<NamespaceSymbol>(SymbolID::global)));
        BOOST_TEST(!corpus.insert(NamespaceSymbol(SymbolID::global)));
        BOOST_TEST(!corpus.modify(widgetId,
            [](Symbol& symbol) { symbol.id = SymbolID::global; }));
        BOOST_TEST(corpus.exists(widgetId));
        BOOST_TEST(corpus.size() == size);

        // The members written last are the ones a lookup finds
        std::vector<SymbolID> members;
        BOOST_TEST(corpus.modify<NamespaceSymbol>(SymbolID::global,
            [&](NamespaceSymbol& symbol)
            { members = std::exchange(symbol.Members.Namespaces, {}); }));
        BOOST_TEST(!members.empty());
        BOOST_TEST(!corpus.lookup("lib").has_value());
        BOOST_TEST(!corpus.modify<NamespaceSymbol>(SymbolID::global,
            [&](NamespaceSymbol& symbol)
            {
                symbol.Members.Namespaces = members;
                symbol.id = widgetId;
            }));
        BOOST_TEST(global.id == SymbolID::global);
        BOOST_TEST(corpus.lookup("lib::widget").has_value());
        BOOST_TEST(!corpus.modify<RecordSymbol>(
            SymbolID::global, [](RecordSymbol&) {}));

        // It moves with the corpus
        Corpus moved = std::move(corpus);
        BOOST_TEST(moved.lookup("lib::widget").has_value());
        BOOST_TEST(moved.globalNamespace().Members.Namespaces == members);
    }

    /*  `clear` leaves an empty corpus that takes symbols again. */
    void
    testClear()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<WidgetCorpus> built =
            buildWidget(reporter, "mrdocs-corpus-clear");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = built->corpus;
        SymbolID const widgetId = built->widgetId;
        RecordSymbol widget = *corpus.get<RecordSymbol>(widgetId);

        BOOST_TEST(corpus.modify<NamespaceSymbol>(SymbolID::global,
            [](NamespaceSymbol& symbol) { symbol.doc.emplace(); }));

        corpus.clear();
        BOOST_TEST(corpus.empty());
        BOOST_TEST(corpus.size() == 0);
        BOOST_TEST(!corpus.globalNamespace().doc);
        BOOST_TEST(corpus.begin() == corpus.end());
        BOOST_TEST(corpus.exists(SymbolID::global));
        BOOST_TEST(allMembers(corpus.globalNamespace()).empty());
        BOOST_TEST(!corpus.lookup("lib").has_value());

        widget.Parent = SymbolID::global;
        BOOST_TEST(corpus.insert(widget));
        BOOST_TEST(corpus.modify<NamespaceSymbol>(SymbolID::global,
            [&](NamespaceSymbol& symbol)
            { symbol.Members.Records.push_back(widgetId); }));
        BOOST_TEST(corpus.size() == 1);
        BOOST_TEST(corpus.lookup("widget").has_value());
    }

    /*  `modify` changes a held symbol and its lookups; an unheld ID or a wrong kind changes nothing. */
    void
    testModify()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<WidgetCorpus> built = buildWidget(reporter, "mrdocs-corpus-modify");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = built->corpus;
        SymbolID const widgetId = built->widgetId;
        Optional<Symbol const&> const widgetSymbol = corpus.get(widgetId);

        BOOST_TEST(widgetSymbol.has_value());
        MRDOCS_CHECK_OR(widgetSymbol);
        std::size_t const size = corpus.size();

        // A change shows through `get`, and the symbol stays the same
        // object.
        bool const changed = corpus.modify(widgetId, [](Symbol& symbol) {
            symbol.Extraction = ExtractionMode::SeeBelow;
        });
        BOOST_TEST(changed);
        Optional<Symbol const&> const afterChange = corpus.get(widgetId);
        BOOST_TEST(&*afterChange == &*widgetSymbol);
        MRDOCS_CHECK_OR(afterChange);
        BOOST_TEST(afterChange->Extraction == ExtractionMode::SeeBelow);
        BOOST_TEST(corpus.size() == size);

        // The symbol is out of the corpus while the function runs.
        bool heldDuringChange = true;
        BOOST_TEST(corpus.modify(widgetId, [&](Symbol&) {
            heldDuringChange = corpus.exists(widgetId);
        }));
        BOOST_TEST(!heldDuringChange);
        BOOST_TEST(&*corpus.get(widgetId) == &*widgetSymbol);

        // A rename moves the lookups of the symbol to the new name.
        bool const renamed = corpus.modify<RecordSymbol>(widgetId,
            [](RecordSymbol& widget) { widget.Name = "gadget"; });
        BOOST_TEST(renamed);
        BOOST_TEST(find(corpus, "lib", "widget") == nullptr);
        BOOST_TEST(find(corpus, "lib", "gadget") == &*corpus.get(widgetId));

        // An ID the corpus does not hold changes nothing.
        SymbolID const unheldId =
            SymbolID::createFromString("mrdocs-unit-test-unheld");
        bool called = false;
        BOOST_TEST(!corpus.modify(unheldId, [&](Symbol&) { called = true; }));
        BOOST_TEST(!called);

        // The typed form with another kind changes nothing.
        BOOST_TEST(!corpus.modify<NamespaceSymbol>(widgetId,
            [&](NamespaceSymbol&) { called = true; }));
        BOOST_TEST(!called);
        BOOST_TEST(corpus.size() == size);
    }

    /*  Build a corpus from `namespace lib { class widget {}; class gadget {}; }`. */
    static Expected<Corpus>
    buildWidgetAndGadget(report::Reporter& reporter, std::string_view name)
    {
        TestProject project = makeTestProject(name, {}, reporter);
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"),
            "namespace lib {\n"
            "class widget {};\n"
            "class gadget {};\n"
            "}\n").has_value());
        project.config.useCppreferenceTagfile = false;
        return Corpus::build(project.config, reporter);
    }

    /*  `modify` that gives a symbol the ID of another one puts it back under its old ID and returns `false`.

        Dropping it instead would free it while references and the name index
        still point at it.
    */
    void
    testModifyIdCollision()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> built =
            buildWidgetAndGadget(reporter, "mrdocs-corpus-modify-collision");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = *built;

        Symbol const* const widgetSymbol = find(corpus, "lib", "widget");
        Symbol const* const gadgetSymbol = find(corpus, "lib", "gadget");
        BOOST_TEST(widgetSymbol != nullptr);
        BOOST_TEST(gadgetSymbol != nullptr);
        MRDOCS_CHECK_OR(widgetSymbol && gadgetSymbol);
        SymbolID const widgetId = widgetSymbol->id;
        SymbolID const gadgetId = gadgetSymbol->id;
        std::size_t const size = corpus.size();

        // The ID of another symbol: the old ID comes back
        bool const kept = corpus.modify(widgetId, [&](Symbol& widget) {
            widget.id = gadgetId;
            widget.Extraction = ExtractionMode::SeeBelow;
        });
        BOOST_TEST(!kept);
        BOOST_TEST(corpus.size() == size);
        BOOST_TEST(&*corpus.get(widgetId) == widgetSymbol);
        BOOST_TEST(&*corpus.get(gadgetId) == gadgetSymbol);
        BOOST_TEST(widgetSymbol->id == widgetId);
        BOOST_TEST(widgetSymbol->Extraction == ExtractionMode::SeeBelow);
        BOOST_TEST(find(corpus, "lib", "widget") == widgetSymbol);
        BOOST_TEST(find(corpus, "lib", "gadget") == gadgetSymbol);

        // An ID no symbol has: the symbol moves to it
        SymbolID const freeId =
            SymbolID::createFromString("mrdocs-unit-test-free");
        bool const moved = corpus.modify(widgetId, [&](Symbol& widget) {
            widget.id = freeId;
        });
        BOOST_TEST(moved);
        BOOST_TEST(&*corpus.get(freeId) == widgetSymbol);
        BOOST_TEST(!corpus.exists(widgetId));
        BOOST_TEST(corpus.size() == size);
    }

    /*  A walk over IDs collected first changes every symbol once. */
    void
    testWalkWhileModifying()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<Corpus> built =
            buildWidgetAndGadget(reporter, "mrdocs-corpus-walk-modify");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = *built;
        BOOST_TEST(corpus.size() > 1);

        std::vector<SymbolID> ids;
        for (Symbol const& symbol : corpus)
        {
            ids.push_back(symbol.id);
        }
        BOOST_TEST(ids.size() == corpus.size());
        std::size_t changes = 0;
        for (SymbolID const& id : ids)
        {
            BOOST_TEST(corpus.modify(id, [&](Symbol&) { ++changes; }));
        }
        BOOST_TEST(changes == corpus.size());
    }

    /*  The typed `extract` gives a symbol of its kind, and the typed `insert` puts it back. */
    void
    testTypedExtract()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Expected<WidgetCorpus> built =
            buildWidget(reporter, "mrdocs-corpus-typed-extract");
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = built->corpus;
        SymbolID const widgetId = built->widgetId;
        std::size_t const size = corpus.size();

        // Another kind, and an unknown ID, take nothing out
        Polymorphic<NamespaceSymbol> const notNamespace =
            corpus.extract<NamespaceSymbol>(widgetId);
        BOOST_TEST(isNull(notNamespace));
        SymbolID const unheldId =
            SymbolID::createFromString("mrdocs-unit-test-unheld");
        Polymorphic<RecordSymbol> const unheld =
            corpus.extract<RecordSymbol>(unheldId);
        BOOST_TEST(isNull(unheld));
        BOOST_TEST(corpus.size() == size);
        BOOST_TEST(corpus.exists(widgetId));

        // A round trip with a rename
        Polymorphic<RecordSymbol> widget =
            corpus.extract<RecordSymbol>(widgetId);
        BOOST_TEST(!isNull(widget));
        MRDOCS_CHECK_OR(!isNull(widget));
        BOOST_TEST(!corpus.exists(widgetId));
        widget->Name = "gadget";
        BOOST_TEST(corpus.insert(std::move(widget)));
        BOOST_TEST(corpus.size() == size);
        BOOST_TEST(find(corpus, "lib", "gadget") == &*corpus.get(widgetId));
        BOOST_TEST(find(corpus, "lib", "widget") == nullptr);

        // A copy from a `Polymorphic<RecordSymbol> const&`
        Polymorphic<RecordSymbol> const copy =
            corpus.extract<RecordSymbol>(widgetId);
        MRDOCS_CHECK_OR(!isNull(copy));
        BOOST_TEST(corpus.insert(copy));
        BOOST_TEST(&*corpus.get(widgetId) != &*copy);
        BOOST_TEST(!corpus.insert(copy));
        BOOST_TEST(corpus.size() == size);

        // A held ID: the moving typed `insert` leaves its argument as it was
        Polymorphic<RecordSymbol> clash(std::in_place_type<RecordSymbol>, widgetId);
        clash->Name = "clash";
        BOOST_TEST(!corpus.insert(std::move(clash)));
        BOOST_TEST(!isNull(clash));
        BOOST_TEST((!isNull(clash) && clash->Name == "clash"));
        BOOST_TEST(&*corpus.get(widgetId) != &*clash);
        BOOST_TEST(corpus.size() == size);
    }

    /*  A lookup during finalization finds symbols, as `@copybrief widget` does. */
    void
    testLookupDuringFinalize()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-corpus-lookup-finalize", {}, reporter);
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"),
            "namespace lib {\n"
            "/// The widget brief.\n"
            "class widget {};\n"
            "/// @copybrief widget\n"
            "void f();\n"
            "}\n").has_value());
        project.config.useCppreferenceTagfile = false;
        Expected<Corpus> built = Corpus::build(project.config, reporter);
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = *built;
        Symbol const* const widget = find(corpus, "lib", "widget");
        Expected<Symbol const&> const f = corpus.lookup("lib::f");
        BOOST_TEST(widget != nullptr);
        BOOST_TEST(f.has_value());
        MRDOCS_CHECK_OR(widget && f);
        BOOST_TEST(widget->doc.has_value());
        BOOST_TEST(f->doc.has_value());
        MRDOCS_CHECK_OR(widget->doc && f->doc);
        BOOST_TEST(widget->doc->brief.has_value());
        BOOST_TEST(f->doc->brief.has_value());
        MRDOCS_CHECK_OR(widget->doc->brief && f->doc->brief);
        BOOST_TEST(!f->doc->brief->children.empty());
        BOOST_TEST(f->doc->brief->children == widget->doc->brief->children);
    }

    /*  `visitMembers` visits the direct members, and `skipInherited`
        leaves out the inherited ones.
    */
    void
    testVisitMembers()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-corpus-visit-members", {}, reporter);
        BOOST_TEST(files::writeFileText(
            files::appendPath(project.src.path(), "input.cpp"),
            "struct base { void f(); };\n"
            "struct derived : base { struct inner { int x; }; };\n")
                .has_value());
        project.config.useCppreferenceTagfile = false;
        Expected<Corpus> corpus = Corpus::build(project.config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        Expected<Symbol const&> const derived = corpus->lookup("derived");
        BOOST_TEST(derived.has_value());
        MRDOCS_CHECK_OR(derived);

        std::vector<std::string> all;
        corpus->visitMembers(derived->asRecord(), [&](Symbol const& member)
        {
            all.push_back(member.Name);
        });
        std::ranges::sort(all);
        BOOST_TEST((all == std::vector<std::string>{"f", "inner"}));

        std::vector<std::string> own;
        corpus->visitMembers<Corpus::VisitMembersOptions{.skipInherited = true}>(
            derived->asRecord(), [&](Symbol const& member)
        {
            own.push_back(member.Name);
        });
        BOOST_TEST((own == std::vector<std::string>{"inner"}));
    }

    /*  `templateArguments` writes the arguments of every part of the name.
    */
    void
    testQualifiedName()
    {
        Corpus const corpus = buildTestCorpus(
            "namespace lib {\n"
            "template <class T> struct box;\n"
            "template <> struct box<int> { int get(); };\n"
            "}\n");
        Symbol const& get = corpus.lookup("lib::box<int>::get").value();
        constexpr Corpus::QualifiedNameOptions withArguments{
            .templateArguments = true};
        BOOST_TEST_EQ(corpus.qualifiedName(get), "lib::box::get");
        BOOST_TEST_EQ(
            corpus.qualifiedName(get, withArguments), "lib::box<int>::get");
        BOOST_TEST_EQ(
            corpus.qualifiedName(corpus.globalNamespace(), withArguments), "");
    }

    /*  A parameter that is a function is the same as a pointer to it, as in C++.
    */
    void
    testFunctionParameterIsAPointer()
    {
        Corpus const corpus = buildTestCorpus(
            "namespace lib {\n"
            "void f(int);\n"
            "void f(int callback(long));\n"
            "void g(int);\n"
            "void g(int (*callback)(long));\n"
            "}\n");
        for (std::string const name: {"lib::f", "lib::g"})
        {
            Expected<Symbol const&> const number =
                corpus.lookup(name + "(int)");
            Expected<Symbol const&> const function =
                corpus.lookup(name + "(int(long))");
            Expected<Symbol const&> const pointer =
                corpus.lookup(name + "(int (*)(long))");
            BOOST_TEST(number.has_value());
            BOOST_TEST(function.has_value());
            BOOST_TEST(pointer.has_value());
            MRDOCS_CHECK_OR_CONTINUE(number && function && pointer);
            BOOST_TEST((function->id == pointer->id));
            BOOST_TEST((function->id != number->id));
        }
    }

    /*  Run the tests of the suite. */
    void
    run()
    {
        testUnreadableTagfile();
        testTagfileURLOfSeeBelowSymbol();
        testLinksOfComments();
        testUsingDeclarationOfEnum();
        testFindAndGet();
        testInsertAndExtract();
        testGlobalNamespace();
        testClear();
        testTypedExtract();
        testModify();
        testModifyIdCollision();
        testWalkWhileModifying();
        testLookupDuringFinalize();
        testVisitMembers();
        testQualifiedName();
        testFunctionParameterIsAPointer();
    }
};

TEST_SUITE(
    CorpusTest,
    "clang.mrdocs.Corpus");

} // mrdocs
