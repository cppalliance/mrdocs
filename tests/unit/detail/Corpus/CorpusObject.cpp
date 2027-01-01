//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/CorpusObject.hpp>
#include "../../TestProject.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Engines/JavaScript.hpp>
#include <mrdocs/Engines/Lua.hpp>
#include <mrdocs/Extensions/ExtensionRegistry.hpp>
#include <mrdocs/Extensions/LoadedExtensions.hpp>
#include <mrdocs/Extensions/LuaBinding.hpp>
#include <mrdocs/Generator.hpp>
#include <mrdocs/Handlebars.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Proxy.hpp>
#include <mrdocs/Transform.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace mrdocs {

/*  The unit tests of the object that `dom::valueFrom` gives for a corpus. */
struct CorpusObjectTest
{
    /*  A corpus built from `namespace lib { class widget {}; class gadget {}; }`, with its scratch project.

        A script test keeps the addon directory of its scripts while the
        registry loads them.
    */
    struct Built
    {
        // The reporter of the build, set to `fatal` so the run is quiet
        report::Reporter reporter;
        // The scratch project with `input.cpp` and the scripts
        std::optional<TestProject> project;
        // The corpus built from the project
        std::optional<Corpus> corpus;
    };

    /*  Build the corpus of `lib::widget` and `lib::gadget`, with scripts in the addon directory.

        @param built The fixture to fill.
        @param prefix The prefix of the scratch directories.
        @param scripts The scripts to write under `extensions/`.
        @param source The code of the corpus.
    */
    static void
    build(
        Built& built,
        std::string_view prefix,
        std::initializer_list<std::pair<std::string_view, std::string_view>> scripts,
        std::string_view source =
            "namespace lib {\n"
            "class widget {};\n"
            "class gadget {};\n"
            "}\n")
    {
        built.reporter.setMinimumLevel(report::Level::fatal);
        built.project.emplace(makeTestProject(prefix, scripts, built.reporter));
        std::string const root(built.project->src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"), source).has_value());
        built.project->config.useCppreferenceTagfile = false;
        Expected<Corpus> corpus =
            Corpus::build(built.project->config, built.reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        built.corpus.emplace(*std::move(corpus));
    }

    /*  Return the reason of an error, or an empty string.
    */
    static std::string
    reasonOf(Expected<void> const& result)
    {
        return result ? std::string() : std::string(result.error().reason());
    }

    /*  Load and run the transforms of a project, and return the reason of the error, or an empty string.
    */
    static std::string
    transformError(Built& built)
    {
        ExtensionRegistry registry;
        Config const& config = built.project->config;
        Expected<void> applied = registry.loadExtensions(config, built.reporter);
        if (applied)
        {
            applied = registry.applyTransforms(
                *built.corpus, config, built.reporter);
        }
        return reasonOf(applied);
    }

    /*  Return the IDs of the symbols the iterator of `values` gives.
    */
    static std::vector<std::string>
    idsOf(dom::Object const& corpusObject)
    {
        std::vector<std::string> ids;
        dom::Object const iterator =
            corpusObject.get("values").getFunction()().getObject();
        dom::Function const next = iterator.get("next").getFunction();
        for (dom::Value step = next(); !step.get("done").getBool(); step = next())
        {
            ids.emplace_back(step.get("value").get("id").getString().get());
        }
        return ids;
    }

    /*  A write to a symbol object changes the symbol in the corpus through `Corpus::modify`.

        A write of the name, of a nested field (`doc.brief`) and of the ID
        reaches the symbol the corpus holds, and the name index follows a
        rename. A copy of the symbol hashes and compares the same before
        and after a change of its name, doc and members, since the set
        keys it by ID. A write of the ID of another symbol fails with an
        error naming both IDs, and a write of the all-zero ID, or of an ID
        too long for one, fails with an error naming it; both leave the
        symbol under its ID. A write of
        a free ID moves the symbol, the object follows it, `values` gives
        the new ID, and an object of the symbol taken before the write
        reaches nothing.

        A symbol object holds the corpus, the ID and the path of a field,
        never a pointer into the corpus.
    */
    void
    testSymbolWrites()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-writes", {});
        MRDOCS_CHECK_OR(built.corpus);
        Corpus& corpus = *built.corpus;
        Expected<Symbol const&> const widgetSymbol =
            corpus.lookup("lib::widget");
        Expected<Symbol const&> const gadgetSymbol =
            corpus.lookup("lib::gadget");
        BOOST_TEST(widgetSymbol.has_value());
        BOOST_TEST(gadgetSymbol.has_value());
        MRDOCS_CHECK_OR(widgetSymbol && gadgetSymbol);
        SymbolID const widgetId = widgetSymbol->id;
        SymbolID const gadgetId = gadgetSymbol->id;
        Symbol const* const widgetAddress = &*widgetSymbol;
        Polymorphic<Symbol> const before(
            std::in_place_type<RecordSymbol>,
            static_cast<RecordSymbol const&>(*widgetSymbol));

        dom::Object const corpusObject = dom::valueFrom(corpus).getObject();
        dom::Value const widgetValue =
            corpusObject.get("get").getFunction()(toBase58Str(widgetId));
        BOOST_TEST(widgetValue.isObject());
        MRDOCS_CHECK_OR(widgetValue.isObject());
        dom::Object widget = widgetValue.getObject();

        // A rename lands in the corpus and in its name index
        widget.set("name", "renamed");
        BOOST_TEST(&*corpus.get(widgetId) == widgetAddress);
        BOOST_TEST(widgetAddress->Name == "renamed");
        BOOST_TEST(corpus.lookup("lib::renamed").has_value());
        BOOST_TEST(!corpus.lookup("lib::widget").has_value());

        // A nested write goes through the symbol
        widget.set("doc", dom::Object());
        dom::Value const doc = widget.get("doc");
        BOOST_TEST(doc.isObject());
        MRDOCS_CHECK_OR(doc.isObject());
        doc.getObject().set("brief", "A widget.");
        BOOST_TEST(widgetAddress->doc.has_value());
        BOOST_TEST((widgetAddress->doc && widgetAddress->doc->brief.has_value()));

        // The set hashes and compares the symbol by its ID alone
        Polymorphic<Symbol> const after(
            std::in_place_type<RecordSymbol>,
            static_cast<RecordSymbol const&>(*widgetAddress));
        detail::PolymorphicSymbolHasher const hasher;
        detail::PolymorphicSymbolEqual const equal;
        BOOST_TEST(hasher(before) == hasher(after));
        BOOST_TEST(equal(before, after));
        BOOST_TEST(hasher(after) == hasher(widgetId));

        // The ID of another symbol: an error naming both, and the old ID
        std::string message;
        try
        {
            widget.set("id", toBase58Str(gadgetId));
        }
        catch (std::exception const& ex)
        {
            message = ex.what();
        }
        BOOST_TEST(message.find(toBase58Str(widgetId)) != std::string::npos);
        BOOST_TEST(message.find(toBase58Str(gadgetId)) != std::string::npos);
        BOOST_TEST(&*corpus.get(widgetId) == widgetAddress);
        BOOST_TEST(&*corpus.get(gadgetId) == &*gadgetSymbol);

        // An ID too long for a symbol ID, and the all-zero ID: an error
        // naming it, and the old ID
        for (std::string const& invalidId : {
                 std::string("1111111111111111111111111111"),
                 toBase58Str(SymbolID::invalid)})
        {
            message.clear();
            try
            {
                widget.set("id", invalidId);
            }
            catch (std::exception const& ex)
            {
                message = ex.what();
            }
            BOOST_TEST(message.find(invalidId) != std::string::npos);
            BOOST_TEST(&*corpus.get(widgetId) == widgetAddress);
            BOOST_TEST(widgetAddress->id == widgetId);
        }

        // A free ID: the symbol moves, the object follows it, `values`
        // gives the new ID, and so does an object of the symbol taken
        // before the write
        dom::Object const earlier = corpusObject.get("get")
            .getFunction()(toBase58Str(widgetId)).getObject();
        std::size_t const sizeBefore = corpus.size();
        SymbolID const freeId =
            SymbolID::createFromString("mrdocs-unit-test-free");
        widget.set("id", toBase58Str(freeId));
        BOOST_TEST(&*corpus.get(freeId) == widgetAddress);
        BOOST_TEST(!corpus.exists(widgetId));
        widget.set("name", "moved");
        BOOST_TEST(widgetAddress->Name == "moved");
        BOOST_TEST(widget.get("name").getString() == "moved");
        BOOST_TEST((valueIdentityOf(earlier) == valueIdentityOf(widget)));
        BOOST_TEST(earlier.get("name").getString() == "moved");
        std::vector<std::string> const idsAfter = idsOf(corpusObject);
        BOOST_TEST(std::ranges::count(idsAfter, toBase58Str(freeId)) == 1);
        BOOST_TEST(std::ranges::count(idsAfter, toBase58Str(widgetId)) == 0);
        BOOST_TEST(idsAfter.size() == sizeBefore);
    }

    /*  The corpus object of a transform adds, deletes and counts symbols like a JavaScript `Set`.

        `add` builds a function with a new ID in `lib` and returns the
        same corpus object, and once `lib` lists it, a lookup finds it;
        `has`, `size` and `values` follow. An `add` of a held ID, of the
        all-zero ID or of an ID too long for one fails naming it, `forEach` passes each symbol twice and
        the corpus object, `values` gives every symbol, `delete` of an
        unknown ID is false, `delete` of the function is true, and `clear`
        leaves the global namespace, which is not one of the symbols.

        The operations go through `Corpus::insert` and `Corpus::extract`,
        and the name index has to follow them.
    */
    void
    testSetOperations()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-set", {});
        MRDOCS_CHECK_OR(built.corpus);
        Corpus& corpus = *built.corpus;
        Expected<Symbol const&> const lib = corpus.lookup("lib");
        BOOST_TEST(lib.has_value());
        MRDOCS_CHECK_OR(lib);
        SymbolID const libId = lib->id;
        std::size_t const size = corpus.size();
        SymbolID const addedId =
            SymbolID::createFromString("mrdocs-unit-test-added");

        dom::Object const corpusObject = dom::valueFrom(corpus).getObject();
        dom::Function const add = corpusObject.get("add").getFunction();
        dom::Function const remove = corpusObject.get("delete").getFunction();
        dom::Function const has = corpusObject.get("has").getFunction();
        dom::Function const clear = corpusObject.get("clear").getFunction();
        BOOST_TEST(corpusObject.get("size").getInteger() ==
            static_cast<std::int64_t>(size));

        dom::Object added;
        added.set("kind", "function");
        added.set("id", toBase58Str(addedId));
        added.set("name", "added");
        added.set("parent", toBase58Str(libId));
        Expected<dom::Value> const returned = add.tryInvoke(added);
        BOOST_TEST(returned.has_value());
        BOOST_TEST((returned && returned->isObject() &&
            valueIdentityOf(returned->getObject()) == valueIdentityOf(corpusObject)));
        BOOST_TEST(corpus.exists(addedId));
        BOOST_TEST(corpus.get<FunctionSymbol>(addedId).has_value());
        BOOST_TEST(has(toBase58Str(addedId)).getBool());
        BOOST_TEST(corpusObject.get("size").getInteger() ==
            static_cast<std::int64_t>(size + 1));
        BOOST_TEST(idsOf(corpusObject).size() == size + 1);

        // The corpus adds no member to `lib`: the caller does
        BOOST_TEST(!corpus.lookup("lib::added").has_value());
        BOOST_TEST(corpus.modify<NamespaceSymbol>(libId,
            [&](NamespaceSymbol& ns) { ns.Members.Functions.push_back(addedId); }));
        Expected<Symbol const&> const found = corpus.lookup("lib::added");
        BOOST_TEST(found.has_value());
        BOOST_TEST((found && found->id == addedId));

        // A held ID is an error that names it
        Expected<dom::Value> const again = add.tryInvoke(added);
        BOOST_TEST(!again.has_value());
        if (!again)
        {
            BOOST_TEST(again.error().message().find(toBase58Str(addedId)) !=
                std::string::npos);
        }

        // An ID too long for a symbol ID, and the all-zero ID, are no
        // symbol IDs, and the error names them
        for (std::string const& invalidId : {
                 std::string("1111111111111111111111111111"),
                 toBase58Str(SymbolID::invalid)})
        {
            dom::Object zero;
            zero.set("kind", "function");
            zero.set("id", invalidId);
            Expected<dom::Value> const zeroAdded = add.tryInvoke(zero);
            BOOST_TEST(!zeroAdded.has_value());
            if (!zeroAdded)
            {
                BOOST_TEST(zeroAdded.error().message().find(invalidId) !=
                    std::string::npos);
            }
        }

        // `forEach` passes each symbol twice and the corpus object, and
        // `values` gives every symbol
        std::size_t visited = 0;
        bool sameArguments = true;
        dom::Function const forEach = corpusObject.get("forEach").getFunction();
        dom::Function const count = dom::makeVariadicInvocable(
            [&](dom::Array const& args) -> dom::Expected<dom::Value>
            {
                ++visited;
                sameArguments = sameArguments && args.size() == 3 &&
                    valueIdentityOf(args.get(0).getObject()) ==
                        valueIdentityOf(args.get(1).getObject()) &&
                    valueIdentityOf(args.get(2).getObject()) ==
                        valueIdentityOf(corpusObject);
                return dom::Value(dom::Kind::Undefined);
            });
        BOOST_TEST(forEach.tryInvoke(count).has_value());
        BOOST_TEST(visited == corpus.size());
        BOOST_TEST(sameArguments);
        BOOST_TEST(idsOf(corpusObject).size() == corpus.size());

        SymbolID const unknownId =
            SymbolID::createFromString("mrdocs-unit-test-unknown");
        BOOST_TEST(!remove(toBase58Str(unknownId)).getBool());
        BOOST_TEST(remove(toBase58Str(addedId)).getBool());
        BOOST_TEST(!corpus.exists(addedId));
        BOOST_TEST(!has(toBase58Str(addedId)).getBool());
        BOOST_TEST(!corpus.lookup("lib::added").has_value());
        BOOST_TEST(corpus.size() == size);

        BOOST_TEST(clear.tryInvoke().has_value());
        BOOST_TEST(corpus.empty());
        BOOST_TEST(corpusObject.get("size").getInteger() == 0);

        // The global namespace is there after `clear`, and `delete` leaves it
        std::string const globalId = toBase58Str(SymbolID::global);
        BOOST_TEST(has(globalId).getBool());
        BOOST_TEST(!remove(globalId).getBool());
        BOOST_TEST(corpusObject.get("globalNamespace").get("id").getString() ==
            globalId);
    }

    /*  A function of the corpus object that gets a wrong argument fails with an error that names it, and leaves the corpus as it was.

        `has` and `delete` return false, and `get` returns null, since no
        symbol has the argument as its ID.
    */
    void
    testWrongArguments()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-arguments", {});
        MRDOCS_CHECK_OR(built.corpus);
        Corpus& corpus = *built.corpus;
        std::size_t const size = corpus.size();
        dom::Object const corpusObject = dom::valueFrom(corpus).getObject();
        auto const errorOf = [&](std::string_view function, auto const&... args)
        {
            dom::Expected<dom::Value> const result =
                corpusObject.get(function).getFunction().tryInvoke(args...);
            return result
                ? std::string() : std::string(result.error().message());
        };

        BOOST_TEST(errorOf("lookup") ==
            "corpus.lookup: expected a string name");
        BOOST_TEST(errorOf("lookup", 1) ==
            "corpus.lookup: expected a string name");
        BOOST_TEST(errorOf("forEach") ==
            "corpus.forEach: expected a function");
        BOOST_TEST(errorOf("forEach", "text") ==
            "corpus.forEach: expected a function");
        BOOST_TEST(errorOf("add") ==
            "corpus.add: expected a symbol object");
        BOOST_TEST(errorOf("add", "text") ==
            "corpus.add: expected a symbol object");

        dom::Object symbolObject;
        symbolObject.set("kind", "function");
        BOOST_TEST(errorOf("add", symbolObject) ==
            "corpus.add: the symbol has no id");
        std::string const id = toBase58Str(
            SymbolID::createFromString("mrdocs-unit-test-wrong"));
        symbolObject.set("id", id);
        symbolObject.set("unknown", true);
        std::string const error = errorOf("add", symbolObject);
        BOOST_TEST(error.find(id) != std::string::npos);
        BOOST_TEST(error.find("unknown sub-field 'unknown'") !=
            std::string::npos);

        for (std::string_view const function: {"has", "delete"})
        {
            dom::Function const f = corpusObject.get(function).getFunction();
            BOOST_TEST(!f().getBool());
            BOOST_TEST(!f(1).getBool());
        }
        BOOST_TEST(corpusObject.get("get").getFunction()(1).isNull());
        BOOST_TEST(corpus.size() == size);
    }

    /*  An error in the function that a script gives to `forEach` stops the loop, and is the error of the transform.
    */
    void
    testErrorInForEach()
    {
        for (auto const& [name, text]: {
                 std::pair<std::string_view, std::string_view>{"stop.lua", R"lua(
mrdocs.register_transform("stop", function(ctx)
    ctx.corpus.forEach(function(symbol) error("stop here") end)
end)
)lua"},
                 std::pair<std::string_view, std::string_view>{"stop.js", R"js(
mrdocs.register_transform("stop", (ctx) => {
    ctx.corpus.forEach((symbol) => { throw new Error("stop here"); });
});
)js"}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-stop", {{name, text}});
            MRDOCS_CHECK_OR_CONTINUE(built.corpus);
            BOOST_TEST(transformError(built).find("stop here") !=
                std::string::npos);
        }
    }

    /*  A loop of a script goes on while the script adds, deletes and renumbers symbols, like a loop over a JavaScript `Set`.

        Each script adds 24 functions, which come last and in order, and
        each step below changes the corpus inside a loop:

        1. A deleted symbol is skipped, and an added one is visited last.
        2. A symbol keeps its place when its ID changes.
        3. A symbol that is deleted and added again is visited once, last.
        4. When most of the symbols are deleted, the loop visits each of the
        others once.
        5. After `clear`, the loop visits what is added.

        An iterator that reached the end stays there after an `add`.
    */
    void
    testLoops()
    {
        std::string ids;
        for (int i = 0; i < 27; ++i)
        {
            ids += std::format("{}\"{}\"", i == 0 ? "" : ", ", toBase58Str(
                SymbolID::createFromString(std::format("mrdocs-loop-{}", i))));
        }
        std::string const lua = "local IDS = {" + ids + R"lua(}
mrdocs.register_transform("loops", function(ctx)
    local corpus = ctx.corpus
    local function add(i)
        corpus.add({ kind = "function", id = IDS[i], name = "f" .. i })
    end
    local function visit(action)
        local visited = {}
        for _, symbol in pairs(corpus) do
            local id = symbol.id
            visited[#visited + 1] = id
            action(symbol, id)
        end
        return visited
    end
    local function same(actual, expected, what)
        local a, e = table.concat(actual, " "), table.concat(expected, " ")
        assert(a == e, what .. ": " .. a .. " instead of " .. e)
    end
    local function slice(list, first, last)
        return table.move(list, first, last or #list, 1, {})
    end

    local expected = visit(function() end)
    for i = 1, 24 do add(i); expected[#expected + 1] = IDS[i] end
    same(visit(function() end), expected, "insertion order")

    local first = #expected - 23
    local visited = visit(function(symbol, id)
        if id == IDS[1] then
            corpus.delete(IDS[2])
            corpus.delete(symbol)
            add(25)
            assert(not corpus.get(IDS[1]) and not corpus.get(IDS[2]), "get after a delete")
            assert(corpus.get(IDS[25]).name == "f25", "get after an add")
        end
    end)
    table.remove(expected, first + 1)
    expected[#expected + 1] = IDS[25]
    same(visited, expected, "delete and add in a loop")
    table.remove(expected, first)

    visited = visit(function(symbol, id)
        if id == IDS[3] then
            symbol.id = IDS[26]
            assert(corpus.get(IDS[26]) == symbol and not corpus.get(IDS[3]), "get after a change of an ID")
        end
    end)
    same(visited, expected, "change of an ID in a loop")
    expected[first] = IDS[26]
    same(visit(function() end), expected, "place after a change of an ID")

    visited = visit(function(_, id)
        if id == IDS[4] then
            corpus.delete(IDS[5])
            add(5)
            assert(corpus.get(IDS[5]).name == "f5", "symbol added again")
        end
    end)
    table.remove(expected, first + 2)
    expected[#expected + 1] = IDS[5]
    same(visited, expected, "delete and add again in a loop")

    visited = visit(function(_, id)
        if id == IDS[20] then
            for i = 1, #expected do
                if expected[i] == id then break end
                corpus.delete(expected[i])
            end
        end
    end)
    same(visited, expected, "most of the symbols deleted in a loop")
    expected = slice(expected, #expected - 6)
    same(visit(function() end), expected, "symbols left")
    assert(corpus.size == 7, "size")

    local iterator = corpus.values()
    local values = {}
    for _, symbol in pairs(iterator) do values[#values + 1] = symbol.id end
    same(values, expected, "values")
    add(27)
    assert(iterator.next().done, "an iterator stays at its end")

    visited = visit(function(_, id)
        if id == expected[1] then
            corpus.clear()
            add(1)
        end
    end)
    same(visited, { expected[1], IDS[1] }, "clear in a loop")
    assert(not pcall(function() visit(function() error("stop") end) end), "error in a loop")
end)
)lua";
        std::string const js = "const IDS = [" + ids + R"js(];
mrdocs.register_transform("loops", function(ctx) {
    const corpus = ctx.corpus;
    const add = (i) => corpus.add({ kind: "function", id: IDS[i], name: "f" + i });
    const visit = (action) => {
        const visited = [];
        for (const symbol of corpus) {
            const id = symbol.id;
            visited.push(id);
            action(symbol, id);
        }
        return visited;
    };
    const same = (actual, expected, what) => {
        if (actual.join(" ") !== expected.join(" "))
            throw new Error(what + ": " + actual.join(" ") + " instead of " + expected.join(" "));
    };
    const nothing = () => {};

    let expected = visit(nothing);
    const first = expected.length;
    for (let i = 0; i < 24; ++i) { add(i); expected.push(IDS[i]); }
    same(visit(nothing), expected, "insertion order");

    let visited = [];
    corpus.forEach((symbol) => {
        const id = symbol.id;
        visited.push(id);
        if (id === IDS[0]) {
            corpus.delete(IDS[1]);
            corpus.delete(symbol);
            add(24);
            if (corpus.get(IDS[0]) || corpus.get(IDS[1])) throw new Error("get after a delete");
            if (corpus.get(IDS[24]).name !== "f24") throw new Error("get after an add");
        }
    });
    expected.splice(first + 1, 1);
    expected.push(IDS[24]);
    same(visited, expected, "delete and add in a loop");
    expected.splice(first, 1);

    visited = visit((symbol, id) => {
        if (id === IDS[2]) {
            symbol.id = IDS[25];
            if (corpus.get(IDS[25]) !== symbol || corpus.get(IDS[2]))
                throw new Error("get after a change of an ID");
        }
    });
    same(visited, expected, "change of an ID in a loop");
    expected[first] = IDS[25];
    same(visit(nothing), expected, "place after a change of an ID");

    visited = visit((symbol, id) => {
        if (id === IDS[3]) {
            corpus.delete(IDS[4]);
            add(4);
            if (corpus.get(IDS[4]).name !== "f4") throw new Error("symbol added again");
        }
    });
    expected.splice(first + 2, 1);
    expected.push(IDS[4]);
    same(visited, expected, "delete and add again in a loop");

    visited = visit((symbol, id) => {
        if (id === IDS[19])
            expected.slice(0, expected.indexOf(id)).forEach((other) => corpus.delete(other));
    });
    same(visited, expected, "most of the symbols deleted in a loop");
    expected = expected.slice(-7);
    same(visit(nothing), expected, "symbols left");
    if (corpus.size !== 7) throw new Error("size");

    const iterator = corpus.values();
    same([...iterator].map((s) => s.id), expected, "values");
    add(26);
    if (!iterator.next().done) throw new Error("an iterator stays at its end");

    visited = visit((symbol, id) => { if (id === expected[0]) { corpus.clear(); add(0); } });
    same(visited, [expected[0], IDS[0]], "clear in a loop");
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"loops.lua", lua},
                 std::pair<std::string_view, std::string_view>{"loops.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-loops", {{name, text}});
            MRDOCS_CHECK_OR_CONTINUE(built.corpus);
            Corpus& corpus = *built.corpus;
            BOOST_TEST(transformError(built) == "");
            BOOST_TEST(corpus.size() == 1);
            BOOST_TEST(corpus.exists(SymbolID::createFromString("mrdocs-loop-0")));
        }
    }

    /*  A transform in C++ that deletes the function `added` and adds the function `native`.
    */
    class NativeTransform final
        : public Transform
    {
        SymbolID added_;

    public:
        explicit
        NativeTransform(SymbolID const& added)
            : added_(added)
        {
        }

        std::string_view
        id() const noexcept override
        {
            return "native";
        }

        Expected<void>
        apply(Corpus& corpus, Config const&, report::Reporter&) const override
        {
            BOOST_TEST(!corpus.extract(added_).valueless_after_move());
            FunctionSymbol native(
                SymbolID::createFromString("mrdocs-kept-native"));
            native.Name = "native";
            BOOST_TEST(corpus.insert(std::move(native)));
            return {};
        }
    };

    /*  A script gets one object for each thing it reads.

        The corpus, its functions, its symbols and every part of them are equal
        to the ones the script kept, in the same transform and in the next one,
        with a garbage collection in between. The object of a symbol follows a
        write of its ID, and so do its fields. Once a symbol takes the ID of a
        deleted one, the object of the deleted one reaches nothing.

        The transform `parts` compares the parameters of a function, and then
        gives it 200 of them, so the vector moves. Each element read after that is
        the object of its own parameter.

        The JavaScript objects still work after a script defines a property on
        them or tries to freeze them.

        Two scripts reach objects that are being freed. The JavaScript one
        keeps the target of a proxy without the proxy. The Lua one reads a
        value in a `__gc` that runs while the state closes.
    */
    void
    testSameObjects()
    {
        std::string const other =
            toBase58Str(SymbolID::createFromString("mrdocs-same-2"));
        std::string const lib =
            toBase58Str(SymbolID::createFromString("mrdocs-same-3"));
        std::string const fn =
            toBase58Str(SymbolID::createFromString("mrdocs-same-4"));
        std::string const lua = "local OTHER, LIB, FN = \"" + other +
            "\", \"" + lib + "\", \"" + fn + R"lua("
local saved, find, widget, gadget
local keys = {}
mrdocs.register_transform("keep", function(ctx)
    saved, find = ctx.corpus, ctx.corpus.lookup
    widget, gadget = find("lib::widget"), find("lib::gadget")
    keys[saved], keys[find], keys[widget] = "corpus", "lookup", "widget"
    assert(saved == ctx.corpus, "corpus in one transform")
    assert(find == ctx.corpus.lookup, "function in one transform")
    assert(find ~= ctx.corpus.get, "another function")
    assert(widget == ctx.corpus.get(widget.id), "symbol in one transform")
    assert(widget ~= find("lib::gadget"), "another symbol")
    assert(ctx.corpus.globalNamespace == ctx.corpus.globalNamespace, "global namespace")
    for _, symbol in pairs(ctx.corpus) do
        assert(symbol == ctx.corpus.get(symbol.id), "symbol of a loop")
    end
    for i = 1, 3000 do local _ = ctx.corpus.values() end
    collectgarbage()
    assert(keys[ctx.corpus] == "corpus", "key of a table")
end)
mrdocs.register_transform("compare", function(ctx)
    assert(saved == ctx.corpus, "corpus in two transforms")
    assert(find == ctx.corpus.lookup, "function in two transforms")
    assert(widget == ctx.corpus.lookup("lib::widget"), "symbol in two transforms")
    assert(keys[ctx.corpus.lookup] == "lookup", "key of an earlier transform")
    assert(keys[find("lib::widget")] == "widget", "symbol as a key")
    widget.id = OTHER
    assert(widget == ctx.corpus.get(OTHER), "symbol with another id")
    assert(widget.name == "widget", "read after the write of the id")
    local members = find("lib").members
    find("lib").id = LIB
    assert(#members.records == 2, "field after the write of the id")
    local id = gadget.id
    ctx.corpus.delete(gadget)
    widget.id = id
    assert(widget == ctx.corpus.get(id), "symbol with the id of a deleted one")
    assert(gadget.name == nil, "deleted symbol whose id is taken")
end)
mrdocs.register_transform("parts", function(ctx)
    local corpus = ctx.corpus
    assert(corpus.add({ kind = "function", id = FN, name = "f",
        params = { { name = "p1" }, { name = "p2" } } }) == corpus, "result of add")
    local f = corpus.get(FN)
    f.doc = { brief = "A function." }
    assert(f.doc == f.doc and f.params == f.params, "parts of a symbol")
    assert(f.params[1] == f.params[1] and f.params[1] ~= f.params[2], "elements")
    assert(f.equals(f) and f.equals == f.equals and not f.equals(f.doc), "equals of a symbol")
    assert(not f.equals() and not f.equals(FN) and not f.equals({ id = FN }), "equals of another value")
    assert(f:equals(f) and not f:equals(corpus.lookup("lib")) and not f:equals(nil), "equals with a colon")
    assert(corpus:lookup("lib") == corpus.lookup("lib"), "lookup with a colon")
    assert(f.params:equals(f.params) and not f.params:equals(f.doc), "equals of a list with a colon")
    assert(f.params.equals(f.params) and not f.params.equals(f.params[1]), "equals of a list")
    assert(f.params.other == nil, "another key of a list")
    for key in pairs(f) do assert(key ~= "equals", "equals is listed") end
    local first = f.params[1]
    local list = {}
    for i = 1, 200 do list[i] = { name = "p" .. i } end
    f.params = list
    assert(first.name == "p1" and first.equals(f.params[1]), "element after a move")
    for i = 1, 200 do
        assert(f.params[i].name == "p" .. i and f.params[i] == f.params[i], "element " .. i)
    end
    corpus.tag = "added"
    corpus, f, first = nil, nil, nil
    collectgarbage()
    assert(ctx.corpus.tag == "added", "key after a collection")
    ctx.corpus.delete(FN)
end)
mrdocs.register_transform("close", function(ctx)
    closing = ctx.corpus
    closing.box = { v = "kept" }
    guard = setmetatable({}, { __gc = function()
        local late = closing.box
        closing.box = 1
        assert(late.v == "kept")
    end })
    box = closing.box
end)
mrdocs.register_generator("late", function(ctx)
    assert(ctx.corpus == ctx.corpus, "corpus of a generator")
    assert(ctx.corpus.get == ctx.corpus.get, "function of a generator")
    local lib = ctx.corpus.get(LIB)
    assert(lib == ctx.corpus.get(LIB) and lib.members == lib.members, "symbol of a generator")
    assert(lib.members.records == lib.members.records, "list of a generator")
    assert(lib.equals(ctx.corpus.get(LIB)) and not lib.equals(lib.members), "equals of a generator")
    assert(ctx.corpus ~= saved, "read-only corpus")
end)
)lua";
        std::string const js = "const OTHER = \"" + other + "\", LIB = \"" +
            lib + "\", FN = \"" + fn + R"js(";
let saved, find, widget, gadget;
const keys = new Map();
const check = (ok, what) => { if (!ok) throw new Error(what); };
mrdocs.register_transform("keep", function(ctx) {
    saved = ctx.corpus;
    find = ctx.corpus.lookup;
    widget = find("lib::widget");
    gadget = find("lib::gadget");
    keys.set(saved, "corpus").set(find, "lookup").set(widget, "widget");
    check(saved === ctx.corpus, "corpus in one transform");
    check(find === ctx.corpus.lookup, "function in one transform");
    check(find !== ctx.corpus.get, "another function");
    check(widget === ctx.corpus.get(widget.id), "symbol in one transform");
    check(widget !== find("lib::gadget"), "another symbol");
    check(ctx.corpus.globalNamespace === ctx.corpus.globalNamespace, "global namespace");
    for (const symbol of ctx.corpus) {
        check(symbol === ctx.corpus.get(symbol.id), "symbol of a loop");
    }
    ctx.corpus.forEach((symbol, again, corpus) =>
        check(symbol === again && corpus === ctx.corpus, "forEach"));
    for (let i = 0; i < 3000; ++i) { ctx.corpus.values(); }
    check(keys.get(ctx.corpus) === "corpus", "key of a map");
});
mrdocs.register_transform("compare", function(ctx) {
    check(saved === ctx.corpus, "corpus in two transforms");
    check(find === ctx.corpus.lookup, "function in two transforms");
    check(widget === ctx.corpus.lookup("lib::widget"), "symbol in two transforms");
    check(keys.get(ctx.corpus.lookup) === "lookup", "key of an earlier transform");
    check(keys.get(find("lib::widget")) === "widget", "symbol as a key");
    widget.id = OTHER;
    check(widget === ctx.corpus.get(OTHER), "symbol with another id");
    check(widget.name === "widget", "read after the write of the id");
    const members = find("lib").members;
    find("lib").id = LIB;
    check(members.records.length === 2, "field after the write of the id");
    const id = gadget.id;
    ctx.corpus.delete(gadget);
    widget.id = id;
    check(widget === ctx.corpus.get(id), "symbol with the id of a deleted one");
    check(gadget.name === undefined, "deleted symbol whose id is taken");
});
mrdocs.register_transform("parts", function(ctx) {
    const corpus = ctx.corpus;
    check(corpus.add({ kind: "function", id: FN, name: "f",
        params: [{ name: "p1" }, { name: "p2" }] }) === corpus, "result of add");
    const f = corpus.get(FN);
    f.doc = { brief: "A function." };
    check(f.doc === f.doc && f.params === f.params, "parts of a symbol");
    check(f.params[0] === f.params[0] && f.params[0] !== f.params[1], "elements");
    check(f.params.includes(f.params[1]) && f.params.indexOf(f.params[1]) === 1, "includes");
    check(f.equals(f) && f.equals === f.equals && !f.equals(f.doc), "equals of a symbol");
    check(!f.equals() && !f.equals(FN) && !f.equals({ id: FN }), "equals of another value");
    check(f.params.equals(f.params) && !f.params.equals(f.params[0]), "equals of a list");
    check(f.params.some(f.params[1].equals), "equals as a callback");
    check(!Object.keys(f).includes("equals"), "equals is listed");
    const first = f.params[0];
    for (let i = 3; i <= 200; ++i) { f.params.push({ name: "p" + i }); }
    check(first.name === "p1" && first.equals(f.params[0]), "element after a move");
    for (let i = 0; i < 200; ++i) {
        check(f.params[i].name === "p" + (i + 1) && f.params[i] === f.params[i], "element " + i);
    }
    corpus.tag = "added";
    ctx.corpus.delete(FN);
});
mrdocs.register_transform("tag", function(ctx) {
    for (let i = 0; i < 3000; ++i) { ctx.corpus.values(); }
    check(ctx.corpus.tag === "added", "key after a collection");
});
mrdocs.register_transform("attributes", function(ctx) {
    ctx.corpus.box = { v: 1 };
    ctx.corpus.items = [1, 2];
    const reads = [
        () => ctx.corpus, () => ctx.corpus.box, () => ctx.corpus.items,
        () => ctx.corpus.lookup("lib::widget") || widget];
    for (const read of reads) {
        const keys = Object.keys(read()).join();
        Object.defineProperty(read(), "seen", { value: true });
        Object.defineProperty(read(), Symbol("s"), { value: true });
        for (const change of ["freeze", "seal", "preventExtensions"]) {
            let reason = "";
            try { Object[change](read()); } catch (e) { reason = String(e); }
            check(reason.includes("cannot freeze"), change + ": " + reason);
        }
        let reason = "";
        try {
            Object.defineProperty(read(), "fixed", { configurable: false });
        } catch (e) { reason = String(e); }
        check(reason.includes("TypeError"), "fixed: " + reason);
        check(Object.keys(read()).join() === keys, "keys after " + keys);
        check(Object.isExtensible(read()), "extensible");
    }
    Object.defineProperty(ctx.corpus.items, "length", { value: 0 });
    check(ctx.corpus.items.length === 2, "length of an array");
    check(JSON.stringify(ctx.corpus.box) === '{"v":1}', "JSON of an object");
    check(JSON.stringify(ctx.corpus.items) === "[1,2]", "JSON of an array");
    JSON.stringify(widget);
});
let target;
mrdocs.register_transform("target", function(ctx) {
    ctx.corpus.list = [1, 2, 3];
    (function() {
        const list = ctx.corpus.list;
        Object.defineProperty(list, "me", { get() { return this; } });
        target = list.me;
    })();
    for (let i = 0; i < 20000; ++i) { const garbage = { a: [i, "x" + i] }; }
    const again = ctx.corpus.list;
    check(Array.isArray(again) && again.length === 3 && again[1] === 2,
        "value whose proxy was collected");
});
mrdocs.register_generator("late", function(ctx) {
    check(ctx.corpus === ctx.corpus, "corpus of a generator");
    check(ctx.corpus.get === ctx.corpus.get, "function of a generator");
    const lib = ctx.corpus.get(LIB);
    check(lib === ctx.corpus.get(LIB) && lib.members === lib.members, "symbol of a generator");
    check(lib.members.records === lib.members.records, "list of a generator");
    check(lib.equals(ctx.corpus.get(LIB)) && !lib.equals(lib.members), "equals of a generator");
    check(ctx.corpus !== saved, "read-only corpus");
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"same.lua", lua},
                 std::pair<std::string_view, std::string_view>{"same.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-same", {{name, text}});
            MRDOCS_CHECK_OR_CONTINUE(built.corpus);
            Config const& config = built.project->config;
            ExtensionRegistry registry;
            BOOST_TEST(registry.loadExtensions(config, built.reporter).has_value());
            BOOST_TEST(reasonOf(registry.applyTransforms(
                *built.corpus, config, built.reporter)) == "");
            Generator const* const generator = registry.generators().find("late");
            BOOST_TEST(generator != nullptr);
            MRDOCS_CHECK_OR_CONTINUE(generator);
            BOOST_TEST(reasonOf(generator->build(
                *built.corpus, config, built.reporter)) == "");
        }
    }

    /*  The read-only and the writable object of a symbol are equal, and are different objects for a script.
    */
    void
    testObjectsOfOneSymbol()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-equals", {});
        MRDOCS_CHECK_OR(built.corpus);
        Corpus& corpus = *built.corpus;
        auto const symbolOf = [](
            dom::Value const& corpusObject, std::string_view name)
        {
            return corpusObject.get("lookup").getFunction()(name).getObject();
        };
        auto const equals = [](
            dom::Object const& proxyObject, dom::Value const& otherObject)
        {
            return proxyObject.get("equals")
                .getFunction()(otherObject).getBool();
        };
        dom::Value const writable = dom::valueFrom(corpus);
        dom::Value const readOnly = dom::valueFrom(std::as_const(corpus));
        dom::Object const a = symbolOf(writable, "lib::widget");
        dom::Object const b = symbolOf(readOnly, "lib::widget");
        BOOST_TEST(equals(a, b));
        BOOST_TEST(equals(b, a));
        BOOST_TEST(equals(writable.getObject(), readOnly));
        BOOST_TEST(!equals(a, symbolOf(readOnly, "lib::gadget")));
        BOOST_TEST(!equals(a, writable));
        BOOST_TEST((valueIdentityOf(a) != valueIdentityOf(b)));
        BOOST_TEST((valueIdentityOf(a) ==
            valueIdentityOf(symbolOf(writable, "lib::widget"))));

        // Every field of a deleted symbol is undefined, and it is equal to nothing
        writable.get("delete").getFunction()(a);
        BOOST_TEST(!equals(a, a));
    }

    /*  A write to a key that the object already has is an error, and the key keeps its value.

        The functions `add`, `delete` and `clear` are keys of the writable
        object only, so the read-only one can get a key with these names.
    */
    void
    testWritesOfOwnKeys()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-own-keys", {});
        MRDOCS_CHECK_OR(built.corpus);
        auto const isRefused = [](dom::Value const& corpusObject,
            std::string_view const key)
        {
            dom::Kind const kind = corpusObject.get(key).kind();
            try
            {
                corpusObject.getObject().set(key, "x");
                return false;
            }
            catch (std::runtime_error const&)
            {
                return corpusObject.get(key).kind() == kind;
            }
        };
        dom::Value const writable = dom::valueFrom(*built.corpus);
        dom::Value const readOnly =
            dom::valueFrom(std::as_const(*built.corpus));
        for (std::string_view const key : {"size", "globalNamespace", "values",
            "get", "lookup", "has", "forEach", "equals"})
        {
            BOOST_TEST(isRefused(writable, key));
            BOOST_TEST(isRefused(readOnly, key));
        }
        for (std::string_view const key : {"add", "delete", "clear"})
        {
            BOOST_TEST(isRefused(writable, key));
            BOOST_TEST(readOnly.get(key).isUndefined());
        }
        BOOST_TEST(!isRefused(writable, "mine"));
        BOOST_TEST(writable.get("mine").getString() == "x");
    }

    /*  The object of a deleted symbol never represents a new one.

        `updateCorpusObjectIndices` frees the deleted symbols, so a new symbol can
        get the address of one of them. The new symbols here also take the ID of
        the deleted one, and get a write, one after the other.
    */
    void
    testDeletedSymbolStaysGone()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-gone", {});
        MRDOCS_CHECK_OR(built.corpus);
        Corpus& corpus = *built.corpus;
        dom::Object const object =
            detail::makeCorpusObject(corpus);
        dom::Function const add = object.get("add").getFunction();
        dom::Function const get = object.get("get").getFunction();
        std::string const id =
            toBase58Str(SymbolID::createFromString("mrdocs-gone"));
        std::vector<dom::Object> kept;
        for (std::string_view const how : {"delete", "clear", "extract"})
        {
            for (int i = 0; i < 20; ++i)
            {
                dom::Object symbol;
                symbol.set("kind", "function");
                symbol.set("id", id);
                symbol.set("name", "added");
                add(symbol);
                dom::Object added = get(id).getObject();
                added.set("name", "written");
                BOOST_TEST(added.get("name") == "written");
                for (dom::Object const& gone : kept)
                {
                    BOOST_TEST(gone.get("name").isUndefined());
                    BOOST_TEST(gone.size() == 0);
                }
                kept.push_back(added);
                if (how == "delete")
                {
                    object.get("delete").getFunction()(id);
                }
                else if (how == "clear")
                {
                    object.get("clear").getFunction()();
                }
                else
                {
                    corpus.extract(*fromBase58Str(id));
                }
                detail::updateCorpusObjectIndices(object);
            }
        }

        // The global namespace stays in the corpus, and so does its object
        dom::Value const global = object.get("globalNamespace");
        object.get("clear").getFunction()();
        BOOST_TEST(global.get("kind") == "namespace");
        BOOST_TEST((valueIdentityOf(global.getObject()) ==
            valueIdentityOf(object.get("globalNamespace").getObject())));
    }

    /*  A kept element of a list reads what is at its index now.

        The list loses the element, gets another one, and then its symbol is
        deleted. A read of a missing element gives nothing, and a write is an
        error.
    */
    void
    testKeptElement()
    {
        std::string_view const lua = R"lua(
mrdocs.register_transform("element", function(ctx)
    local f = ctx.corpus.lookup("lib::f")
    local params, second = f.params, f.params[2]
    assert(second.name == "b", "the element")
    f.params = { { name = "only" } }
    assert(second.name == nil, "after the list loses it")
    f.params = { { name = "x" }, { name = "y" } }
    assert(second.name == "y", "after the list has another one")
    ctx.corpus.delete(f)
    assert(second.name == nil and #params == 0, "after the symbol is deleted")
    local ok, message = pcall(function() second.name = "z" end)
    assert(not ok and tostring(message):find("its object is gone", 1, true),
        "a write after the symbol is deleted")
end)
)lua";
        std::string_view const js = R"js(
const check = (ok, what) => { if (!ok) throw new Error(what); };
mrdocs.register_transform("element", (ctx) => {
    const f = ctx.corpus.lookup("lib::f");
    const params = f.params, second = f.params[1];
    check(second.name === "b", "the element");
    f.params = [{ name: "only" }];
    check(second.name === undefined, "after the list loses it");
    f.params = [{ name: "x" }, { name: "y" }];
    check(second.name === "y", "after the list has another one");
    ctx.corpus.delete(f);
    check(second.name === undefined && params.length === 0,
        "after the symbol is deleted");
    let message = "";
    try { second.name = "z"; } catch (error) { message = error.message; }
    check(message.includes("its object is gone"),
        "a write after the symbol is deleted");
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"element.lua", lua},
                 std::pair<std::string_view, std::string_view>{"element.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-element", {{name, text}},
                "namespace lib { void f(int a, int b); }\n");
            MRDOCS_CHECK_OR(built.corpus);
            BOOST_TEST(transformError(built) == "");
        }
    }

    /*  An element at the address of one that moved is another object.

        A list that grows moves its elements and frees the memory of the old
        ones, and C++ can use that memory for the elements of another list. That
        depends on the allocator, so the script tries many times.
    */
    void
    testReusedAddress()
    {
        std::string_view const lua = R"lua(
mrdocs.register_transform("reuse", function(ctx)
    local f, g = ctx.corpus.lookup("lib::f"), ctx.corpus.lookup("lib::g")
    local kept = {}
    for i = 1, 300 do
        f.params = { { name = "a" } }
        local first = f.params[1]
        kept[#kept + 1] = first
        f.params = { { name = "a" }, { name = "last" } }
        assert(first.name == "a", "the element that moved")
        g.params = { { name = "other" } }
        assert(g.params[1].name == "other", "the name of the other element")
        assert(g.params[1] ~= first, "the object of the other element")
    end
end)
)lua";
        std::string_view const js = R"js(
const check = (ok, what) => { if (!ok) throw new Error(what); };
mrdocs.register_transform("reuse", (ctx) => {
    const f = ctx.corpus.lookup("lib::f"), g = ctx.corpus.lookup("lib::g");
    const kept = [];
    for (let i = 0; i < 300; ++i) {
        f.params = [{ name: "a" }];
        const first = f.params[0];
        kept.push(first);
        f.params.push({ name: "last" });
        check(first.name === "a", "the element that moved");
        g.params = [{ name: "other" }];
        check(g.params[0].name === "other", "the name of the other element");
        check(g.params[0] !== first, "the object of the other element");
    }
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"reuse.lua", lua},
                 std::pair<std::string_view, std::string_view>{"reuse.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-reuse", {{name, text}},
                "namespace lib { void f(int a); void g(); }\n");
            MRDOCS_CHECK_OR(built.corpus);
            BOOST_TEST(transformError(built) == "");
        }
    }

    /*  Four threads read one read-only corpus, in one engine and in an engine for each.

        Each thread calls a helper with the objects of two symbols. The helper
        compares them and their parts, so all the threads look up and add
        objects in the table of the engine.
    */
    template <class Context, class Register>
    static void
    testThreads(Corpus const& corpus, Register const& registerHelper, std::string_view script)
    {
        for (bool const oneEngine : {true, false})
        {
            std::vector<Context> engines(oneEngine ? 1 : 4);
            std::vector<handlebars::Handlebars> templates(4);
            for (std::size_t i = 0; i < templates.size(); ++i)
            {
                BOOST_TEST(registerHelper(templates[i], "probe",
                    engines[oneEngine ? 0 : i], script).has_value());
            }
            std::vector<std::string> results(templates.size());
            std::vector<std::thread> threads;
            for (std::size_t i = 0; i < templates.size(); ++i)
            {
                threads.emplace_back([&, i]
                {
                    dom::Function const lookup = dom::valueFrom(corpus)
                        .get("lookup").getFunction();
                    dom::Object context;
                    context.set("widget", lookup("lib::widget"));
                    context.set("lib", lookup("lib"));
                    for (int n = 0; n < 300; ++n)
                    {
                        results[i] = templates[i].render(
                            "{{probe widget lib}}", context);
                        if (results[i] != "widget")
                        {
                            return;
                        }
                    }
                });
            }
            for (std::thread& thread : threads)
            {
                thread.join();
            }
            for (std::string const& result : results)
            {
                BOOST_TEST(result == "widget");
            }
        }
    }

    void
    testThreads()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-threads", {});
        MRDOCS_CHECK_OR(built.corpus);
        testThreads<lua::Context>(*built.corpus,
            [](auto&&... args) { return lua::registerHelper(args...); }, R"lua(
return function(widget, lib)
    local list = lib.members.records
    if widget.loc == widget.loc and lib.members == lib.members and #list == 2
        and list == lib.members.records and not widget.equals(lib) then
        return widget.name
    end
    return "not equal"
end)lua");
        testThreads<js::Context>(*built.corpus,
            [](auto&&... args) { return js::registerHelper(args...); }, R"js(
(function(widget, lib) {
    const list = lib.members.records;
    return widget.loc === widget.loc && lib.members === lib.members && list.length === 2
        && list === lib.members.records && !widget.equals(lib) ? widget.name : "not equal";
}))js");
    }

    /*  The transforms of a run share one corpus object, which a script can keep.

        1. The script transform `keep` keeps `ctx.corpus` and adds the key
           `note` to it.
        2. The script transform `change` deletes `lib::gadget`, changes the ID
           of `lib::widget` and adds the function `added`. The loops of the
           kept object show all of it.
        3. A C++ transform deletes `added` and adds `native`.
        4. A transform of another script finds `note`, and its loop visits
           `native` and not `added`.
    */
    void
    testKeptCorpus()
    {
        SymbolID const addedId = SymbolID::createFromString("mrdocs-kept-1");
        std::string const id = toBase58Str(addedId);
        std::string const other =
            toBase58Str(SymbolID::createFromString("mrdocs-kept-2"));
        std::string const lua = "local ID, OTHER = \"" + id + "\", \"" +
            other + R"lua("
local saved
local function names(corpus)
    local list = {}
    for _, symbol in pairs(corpus) do list[#list + 1] = symbol.name or "" end
    return list
end
mrdocs.register_transform("keep", function(ctx)
    saved = ctx.corpus
    saved.note = "kept"
    assert(#names(saved) == 3, "loop before the changes")
end)
mrdocs.register_transform("change", function(ctx)
    assert(ctx.corpus.note == "kept", "a key of an earlier transform")
    ctx.corpus.delete(ctx.corpus.lookup("lib::gadget"))
    local widget = ctx.corpus.lookup("lib::widget")
    widget.id = OTHER
    ctx.corpus.add({ kind = "function", id = ID, name = "added" })
    local list = names(saved)
    assert(#list == 3 and list[3] == "added", "loop over the kept corpus")
end)
)lua";
        std::string const js = "const ID = \"" + id + "\", OTHER = \"" +
            other + R"js(";
let saved;
const names = (corpus) => [...corpus].map((symbol) => symbol.name);
const check = (ok, what) => { if (!ok) throw new Error(what); };
mrdocs.register_transform("keep", function(ctx) {
    saved = ctx.corpus;
    saved.note = "kept";
    check(names(saved).length === 3, "loop before the changes");
});
mrdocs.register_transform("change", function(ctx) {
    check(ctx.corpus.note === "kept", "a key of an earlier transform");
    ctx.corpus.delete(ctx.corpus.lookup("lib::gadget"));
    const widget = ctx.corpus.lookup("lib::widget");
    widget.id = OTHER;
    ctx.corpus.add({ kind: "function", id: ID, name: "added" });
    const list = names(saved);
    check(list.length === 3 && list[2] === "added", "loop over the kept corpus");
});
)js";
        std::string_view const after = R"lua(
mrdocs.register_transform("after", function(ctx)
    assert(ctx.corpus.note == "kept", "a key of another script")
    local list = {}
    for _, symbol in pairs(ctx.corpus) do list[#list + 1] = symbol.name or "" end
    local names = " " .. table.concat(list, " ") .. " "
    assert(#list == 3 and names:find(" native ", 1, true), "loop after a transform in C++")
end)
)lua";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"kept.lua", lua},
                 std::pair<std::string_view, std::string_view>{"kept.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-kept", {{name, text}});
            MRDOCS_CHECK_OR_CONTINUE(built.corpus);
            TestProject const later = makeTestProject(
                "mrdocs-dom-corpus-after", {{"after.lua", after}}, built.reporter);
            Config const& config = built.project->config;
            ExtensionRegistry loaded;
            BOOST_TEST(loaded.loadExtensions(config, built.reporter).has_value());
            BOOST_TEST(loaded.installTransform(
                std::make_shared<NativeTransform>(addedId)).has_value());
            BOOST_TEST(loaded.loadExtensions(
                later.config, built.reporter).has_value());
            // A registry that was moved still knows which transforms are of
            // scripts, whichever way it moved
            ExtensionRegistry constructed(std::move(loaded));
            ExtensionRegistry registry;
            registry = std::move(constructed);
            BOOST_TEST(reasonOf(registry.applyTransforms(
                *built.corpus, config, built.reporter)) == "");
            BOOST_TEST(built.corpus->size() == 3);
        }
    }

    /*  A corpus object, and each part of it a script keeps, gives an error once its callbacks ended.

        1. The transform `keep` keeps `ctx.corpus`, a function of it, the
           object of a symbol, two fields of symbols and an iterator, and all
           of them work in the transform `use`.
        2. In the generator `late`, each read, write, call and loop is an
           error with the reason, which a script can catch. An uncaught one is
           the error of the generator.
        3. The generator `last` gets the same errors for the corpus, the
           function and the symbol that `late` kept.
    */
    void
    testInvalidatedCorpus()
    {
        std::string_view const lua = R"lua(
local kept, find, draw, doc, records, iterator
local lateCorpus, lateFind, lateDraw
local function fails(what, start, reason, f)
    local ok, message = pcall(f)
    message = tostring(message)
    assert(not ok, what .. " is no error")
    assert(message:find(start .. ": this ctx is no longer valid, because " .. reason, 1, true),
        what .. ": " .. message)
end
mrdocs.register_transform("keep", function(ctx)
    kept, find = ctx.corpus, ctx.corpus.lookup
    kept.note = "kept"
    draw = find("lib::widget")
    draw.doc = { brief = "A widget." }
    doc, records = draw.doc, find("lib").members.records
end)
mrdocs.register_transform("use", function(ctx)
    iterator = kept.values()
    iterator.next()
    assert(kept.size == 3 and find("lib::widget") == draw, "corpus and function")
    assert(draw.name == "widget" and doc.brief and #records == 2, "symbol and fields")
end)
mrdocs.register_generator("late", function(ctx)
    local ended = "the transforms have ended"
    fails("size", "corpus.size", ended, function() return kept.size end)
    fails("function", "corpus.get", ended, function() return kept.get end)
    fails("key", "corpus.note", ended, function() return kept.note end)
    fails("write", "corpus.note", ended, function() kept.note = 1 end)
    fails("loop", "corpus.values", ended, function() for _ in pairs(kept) do end end)
    fails("call", "corpus.lookup", ended, function() return find("lib") end)
    fails("next", "corpus.values", ended, function() return iterator.next() end)
    fails("name", "object.name", ended, function() return draw.name end)
    fails("write of a name", "object.name", ended, function() draw.name = "x" end)
    fails("keys", "object.values", ended, function() for _ in pairs(draw) do end end)
    fails("field", "object.brief", ended, function() return doc.brief end)
    fails("length", "array", ended, function() return #records end)
    fails("element", "array", ended, function() return records[1] end)
    fails("elements", "array", ended, function() for _ in pairs(records) do end end)
    fails("argument", "object.id", ended, function() return ctx.corpus.has(draw) end)
    ctx.corpus.steps = { next = function() return kept end }
    fails("step", "corpus.done", ended, function() for _ in pairs(ctx.corpus.steps) do end end)
    assert(ctx.corpus.size == 3 and ctx.corpus.note == nil, "corpus of the generator")
    lateCorpus, lateFind = ctx.corpus, ctx.corpus.lookup
    lateDraw = lateFind("lib::widget")
end)
mrdocs.register_generator("last", function(ctx)
    local ended = "its generator has ended"
    fails("size", "corpus.size", ended, function() return lateCorpus.size end)
    fails("call", "corpus.lookup", ended, function() return lateFind("lib") end)
    fails("name", "object.name", ended, function() return lateDraw.name end)
    assert(ctx.corpus.lookup("lib::widget").name == "widget", "corpus of the generator")
    return kept.size
end)
)lua";
        std::string_view const js = R"js(
let kept, find, draw, doc, records, iterator;
let lateCorpus, lateFind, lateDraw;
const check = (ok, what) => { if (!ok) throw new Error(what); };
const fails = (what, start, reason, f) => {
    let message;
    try { f(); } catch (e) { message = String(e); }
    check(message !== undefined, what + " is no error");
    check(message.includes(start + ": this ctx is no longer valid, because " + reason),
        what + ": " + message);
};
mrdocs.register_transform("keep", function(ctx) {
    kept = ctx.corpus;
    find = ctx.corpus.lookup;
    kept.note = "kept";
    draw = find("lib::widget");
    draw.doc = { brief: "A widget." };
    doc = draw.doc;
    records = find("lib").members.records;
});
mrdocs.register_transform("use", function(ctx) {
    iterator = kept.values();
    iterator.next();
    check(kept.size === 3 && find("lib::widget") === draw, "corpus and function");
    check(draw.name === "widget" && doc.brief && records.length === 2, "symbol and fields");
});
mrdocs.register_generator("late", function(ctx) {
    const ended = "the transforms have ended";
    fails("size", "corpus.size", ended, () => kept.size);
    fails("function", "corpus.get", ended, () => kept.get);
    fails("key", "corpus.note", ended, () => kept.note);
    fails("write", "corpus.note", ended, () => { kept.note = 1; });
    fails("in", "corpus.size", ended, () => "size" in kept);
    fails("keys of the corpus", "corpus", ended, () => Object.keys(kept));
    fails("loop", "corpus.values", ended, () => [...kept]);
    fails("call", "corpus.lookup", ended, () => find("lib"));
    fails("next", "corpus.values", ended, () => iterator.next());
    fails("name", "object.name", ended, () => draw.name);
    fails("write of a name", "object.name", ended, () => { draw.name = "x"; });
    fails("keys", "object", ended, () => Object.keys(draw));
    fails("JSON", "object.toJSON", ended, () => JSON.stringify(draw));
    fails("field", "object.brief", ended, () => doc.brief);
    fails("length", "array", ended, () => records.length);
    fails("element", "array", ended, () => records[0]);
    fails("elements", "array", ended, () => records.map((id) => id));
    fails("argument", "object.id", ended, () => ctx.corpus.has(draw));
    check(ctx.corpus.size === 3 && ctx.corpus.note === undefined, "corpus of the generator");
    lateCorpus = ctx.corpus;
    lateFind = ctx.corpus.lookup;
    lateDraw = lateFind("lib::widget");
});
mrdocs.register_generator("last", function(ctx) {
    const ended = "its generator has ended";
    fails("size", "corpus.size", ended, () => lateCorpus.size);
    fails("call", "corpus.lookup", ended, () => lateFind("lib"));
    fails("name", "object.name", ended, () => lateDraw.name);
    check(ctx.corpus.lookup("lib::widget").name === "widget", "corpus of the generator");
    return kept.size;
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"invalidated.lua", lua},
                 std::pair<std::string_view, std::string_view>{"invalidated.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-invalidated", {{name, text}});
            MRDOCS_CHECK_OR_CONTINUE(built.corpus);
            Config const& config = built.project->config;
            ExtensionRegistry registry;
            BOOST_TEST(registry.loadExtensions(config, built.reporter).has_value());
            BOOST_TEST(reasonOf(registry.applyTransforms(
                *built.corpus, config, built.reporter)) == "");
            Generator const* const late = registry.generators().find("late");
            Generator const* const last = registry.generators().find("last");
            BOOST_TEST((late && last));
            MRDOCS_CHECK_OR_CONTINUE(late && last);
            BOOST_TEST(reasonOf(late->build(
                *built.corpus, config, built.reporter)) == "");
            BOOST_TEST(reasonOf(last->build(
                *built.corpus, config, built.reporter)).find(
                    "corpus.size: this ctx is no longer valid") !=
                std::string::npos);
        }
    }

    /*  A script reads and changes the global namespace, and can neither delete it nor change its ID.

        The script then clears the corpus. The run goes on, and the global
        namespace is left with no members.
    */
    void
    testGlobalNamespaceOfScripts()
    {
        std::string const lua = R"lua(
mrdocs.register_transform("global", function(ctx)
    local corpus = ctx.corpus
    local global = corpus.globalNamespace
    assert(global.parent == nil and #global.members.namespaces == 1, "members")
    for _, symbol in pairs(corpus) do
        assert(symbol.id ~= global.id, "not in a loop")
    end
    global.members.namespaces = {}
    assert(corpus.lookup("lib") == nil, "lookup after the change")
    assert(corpus.has(global) and not corpus.delete(global), "delete")
    local ok, reason = pcall(function()
        global.id = "4VJaijK5JW7nzEyP8DNJFZ8Bh7iK"
    end)
    assert(not ok and tostring(reason):find("keeps its id"), "write of the id")
    assert(not pcall(function() corpus.globalNamespace = global end), "read-only")
    corpus.clear()
    assert(corpus.size == 0 and corpus.has(global), "clear")
end)
)lua";
        std::string const js = R"js(
mrdocs.register_transform("global", function(ctx) {
    const check = (ok, what) => { if (!ok) throw new Error(what); };
    const reasonOf = (f) => { try { f(); } catch (e) { return String(e); } return ""; };
    const corpus = ctx.corpus;
    const global = corpus.globalNamespace;
    check(!global.parent && global.members.namespaces.length === 1, "members");
    check([...corpus].every((symbol) => symbol.id !== global.id), "not in a loop");
    global.members.namespaces = [];
    check(corpus.lookup("lib") === null, "lookup after the change");
    check(corpus.has(global) && !corpus.delete(global), "delete");
    check(reasonOf(() => { global.id = "4VJaijK5JW7nzEyP8DNJFZ8Bh7iK"; })
        .includes("keeps its id"), "write of the id");
    corpus.clear();
    check(corpus.size === 0 && corpus.has(global), "clear");
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"global.lua", lua},
                 std::pair<std::string_view, std::string_view>{"global.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-global", {{name, text}});
            MRDOCS_CHECK_OR_CONTINUE(built.corpus);
            BOOST_TEST(transformError(built) == "");
            BOOST_TEST(built.corpus->empty());
            BOOST_TEST(allMembers(built.corpus->globalNamespace()).empty());
        }
    }

    /*  A Lua and a JavaScript transform write a symbol, add a function to `lib`, find it, delete it, and count.

        Each script renames `lib::gadget`, walks the corpus with `pairs`
        (Lua) or `for...of` (JavaScript) and with `forEach`, adds the
        function `lib::added`, checks that `add` returns the corpus, lists
        the function in `lib`, checks that `lookup` finds it and that
        `has` and `size` follow, checks that an `add` of the held ID fails
        and that `delete` of an unknown ID is false, takes the function
        out of the members of `lib` and deletes it. A failed check raises a script error, so the transform
        fails. The rename shows through `get`, and the lookup finds the
        new name and not the old one.

        Both engines run because each reaches the symbol objects and the
        corpus functions through its own bridge.
    */
    void
    testScripts()
    {
        SymbolID const addedId =
            SymbolID::createFromString("mrdocs-unit-test-script-added");
        std::string const id = toBase58Str(addedId);
        std::string const lua = std::string(R"lua(
mrdocs.register_transform("set-ops", function(ctx)
    local corpus = ctx.corpus
    assert(corpus[1] == nil and corpus.length == nil and corpus.symbols == nil, "not a list")
    assert(not pcall(function() return #corpus end), "no length")
    local ID = ")lua") + id + R"lua("
    local gadget = corpus.lookup("lib::gadget")
    gadget.name = "renamed"
    local lib = corpus.lookup("lib")
    local size = corpus.size
    local seen = 0
    for position, symbol in pairs(corpus) do
        assert(corpus.has(symbol), "pairs gives symbols")
        seen = seen + 1
        assert(position == seen, "pairs counts from 1")
    end
    assert(seen == size, "pairs visits every symbol")
    local each = 0
    corpus.forEach(function(value, again, set)
        assert(value.id == again.id, "forEach passes the symbol twice")
        assert(set.size == size, "forEach passes the corpus")
        each = each + 1
    end)
    assert(each == size, "forEach visits every symbol")
    local returned = corpus.add({ kind = "function", id = ID, name = "added", parent = lib.id })
    assert(returned.size == size + 1, "add returns the corpus")
    local functions = {}
    for i = 1, #lib.members.functions do functions[i] = lib.members.functions[i] end
    functions[#functions + 1] = ID
    lib.members.functions = functions
    assert(corpus.has(ID), "has after add")
    assert(corpus.size == size + 1, "size after add")
    local found = corpus.lookup("lib::added")
    assert(found and found.id == ID, "lookup after add")
    local ok = pcall(function()
        corpus.add({ kind = "function", id = ID, name = "again" })
    end)
    assert(not ok, "add of a held id")
    local _, reason = pcall(function() corpus.add(found) end)
    assert(tostring(reason):find("already holds"), "add of a held symbol")
    assert(corpus.delete("4VJaijK5JW7nzEyP8DNJFZ8Bh7iK") == false, "delete unknown")
    local kept = {}
    for i = 1, #lib.members.functions do
        if lib.members.functions[i] ~= ID then kept[#kept + 1] = lib.members.functions[i] end
    end
    lib.members.functions = kept
    assert(corpus.delete(ID) == true, "delete")
    assert(not corpus.has(ID), "has after delete")
    assert(corpus.size == size, "size after delete")
    assert(corpus.lookup("lib::added") == nil, "lookup after delete")
end)
)lua";
        std::string const js = std::string(R"js(
mrdocs.register_transform("set-ops", function(ctx) {
    const corpus = ctx.corpus;
    for (const key of [0, "length", "symbols", "map", "filter", "push"])
        if (corpus[key] !== undefined || key in corpus) throw new Error("not a list: " + key);
    if ([...corpus].length !== corpus.size) throw new Error("spread");
    if (new Set(corpus).size !== corpus.size) throw new Error("copy to a Set");
    const ID = ")js") + id + R"js(";
    const gadget = corpus.lookup("lib::gadget");
    gadget.name = "renamed";
    const lib = corpus.lookup("lib");
    const size = corpus.size;
    let seen = 0;
    for (const symbol of corpus) {
        if (!corpus.has(symbol)) throw new Error("for...of gives symbols");
        ++seen;
    }
    if (seen !== size) throw new Error("for...of visits every symbol");
    let each = 0;
    corpus.forEach((value, again, set) => {
        if (value.id !== again.id) throw new Error("forEach passes the symbol twice");
        if (set.size !== size) throw new Error("forEach passes the corpus");
        ++each;
    });
    if (each !== size) throw new Error("forEach visits every symbol");
    const returned = corpus.add({ kind: "function", id: ID, name: "added", parent: lib.id });
    if (returned.size !== size + 1) throw new Error("add returns the corpus");
    lib.members.functions.push(ID);
    if (!corpus.has(ID)) throw new Error("has after add");
    if (corpus.size !== size + 1) throw new Error("size after add");
    const found = corpus.lookup("lib::added");
    if (!found || found.id !== ID) throw new Error("lookup after add");
    let threw = false;
    try { corpus.add({ kind: "function", id: ID, name: "again" }); }
    catch (e) { threw = true; }
    if (!threw) throw new Error("add of a held id");
    const members = lib.members.functions.length;
    lib.members.functions = lib.members.functions;
    if (lib.members.functions.length !== members || !members) throw new Error("list written to itself");
    if (corpus.delete("4VJaijK5JW7nzEyP8DNJFZ8Bh7iK") !== false) throw new Error("delete unknown");
    lib.members.functions = lib.members.functions.filter((f) => f !== ID);
    if (corpus.delete(ID) !== true) throw new Error("delete");
    if (corpus.has(ID)) throw new Error("has after delete");
    if (corpus.size !== size) throw new Error("size after delete");
    if (corpus.lookup("lib::added") !== null) throw new Error("lookup after delete");
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"set_ops.lua", lua},
                 std::pair<std::string_view, std::string_view>{"set_ops.js", js}})
        {
            Built built;
            build(built, "mrdocs-dom-corpus-scripts", {{name, text}});
            MRDOCS_CHECK_OR_CONTINUE(built.corpus);
            Corpus& corpus = *built.corpus;
            Expected<Symbol const&> const gadget = corpus.lookup("lib::gadget");
            BOOST_TEST(gadget.has_value());
            MRDOCS_CHECK_OR_CONTINUE(gadget);
            SymbolID const gadgetId = gadget->id;
            std::size_t const size = corpus.size();
            ExtensionRegistry registry;
            Config const& config = built.project->config;
            BOOST_TEST(registry.loadExtensions(config, built.reporter).has_value());
            Expected<void> const applied =
                registry.applyTransforms(corpus, config, built.reporter);
            BOOST_TEST(applied.has_value());
            if (!applied)
            {
                BOOST_TEST(applied.error().reason() == "");
            }
            Optional<Symbol const&> const renamed = corpus.get(gadgetId);
            BOOST_TEST(renamed.has_value());
            BOOST_TEST((renamed && renamed->Name == "renamed"));
            BOOST_TEST(corpus.lookup("lib::renamed").has_value());
            BOOST_TEST(!corpus.lookup("lib::gadget").has_value());
            BOOST_TEST(!corpus.exists(addedId));
            BOOST_TEST(corpus.size() == size);
        }
    }

    /*  The corpus object of a generator has no set operations, and writes through it throw.

        The object of a `const` corpus lacks `add`, `delete` and
        `clear` and keeps `size`, `globalNamespace`, `has`, `get`,
        `lookup`, `values` and `forEach`. A write of a field of a symbol object read
        from it, such as `name` or `id`, throws and leaves the corpus as
        it was. A Lua generator that calls `corpus.add` on the object it
        receives raises a script error.
    */
    void
    testReadOnlyCorpus()
    {
        Built built;
        build(built, "mrdocs-dom-corpus-readonly", {});
        MRDOCS_CHECK_OR(built.corpus);
        Corpus& corpus = *built.corpus;
        Expected<Symbol const&> const widgetSymbol =
            corpus.lookup("lib::widget");
        BOOST_TEST(widgetSymbol.has_value());
        MRDOCS_CHECK_OR(widgetSymbol);
        SymbolID const widgetId = widgetSymbol->id;
        Symbol const* const widgetAddress = &*widgetSymbol;
        std::size_t const size = corpus.size();

        dom::Value const corpusValue = dom::valueFrom(std::as_const(corpus));
        BOOST_TEST(corpusValue.isObject());
        MRDOCS_CHECK_OR(corpusValue.isObject());
        dom::Object const corpusObject = corpusValue.getObject();
        for (std::string_view const absent : {"add", "delete", "clear"})
        {
            BOOST_TEST(corpusObject.get(absent).isUndefined());
        }
        for (std::string_view const present : {
                 "size", "globalNamespace", "has", "get", "lookup", "values", "forEach"})
        {
            BOOST_TEST(!corpusObject.get(present).isUndefined());
        }
        BOOST_TEST(corpusObject.get("size").getInteger() ==
            static_cast<std::int64_t>(size));

        dom::Value const widgetValue =
            corpusObject.get("get").getFunction()(toBase58Str(widgetId));
        BOOST_TEST(widgetValue.isObject());
        MRDOCS_CHECK_OR(widgetValue.isObject());
        dom::Object widget = widgetValue.getObject();

        // A write of the name, of a nested field and of the ID throws
        auto const throws = [](auto&& write)
        {
            try
            {
                write();
            }
            catch (std::exception const&)
            {
                return true;
            }
            return false;
        };
        BOOST_TEST(throws([&] { widget.set("name", "renamed"); }));
        BOOST_TEST(throws([&] { widget.set("doc", dom::Object()); }));
        SymbolID const freeId =
            SymbolID::createFromString("mrdocs-unit-test-free");
        BOOST_TEST(throws([&] { widget.set("id", toBase58Str(freeId)); }));
        BOOST_TEST(&*corpus.get(widgetId) == widgetAddress);
        BOOST_TEST(!corpus.exists(freeId));
        BOOST_TEST(widgetAddress->Name == "widget");
        BOOST_TEST(!widgetAddress->doc.has_value());
        BOOST_TEST(corpus.lookup("lib::widget").has_value());
        BOOST_TEST(corpus.size() == size);

        // A Lua generator has no `add` on the corpus it receives, and a
        // valid add under `pcall` fails and leaves the corpus as it was
        Expected<Symbol const&> const lib = corpus.lookup("lib");
        BOOST_TEST(lib.has_value());
        MRDOCS_CHECK_OR(lib);
        SymbolID const addedId =
            SymbolID::createFromString("mrdocs-unit-test-added");
        std::string const lua = std::string(R"lua(
mrdocs.register_generator("read-only", function(ctx)
    local corpus = ctx.corpus
    local added = pcall(function()
        corpus.add({ kind = "function", id = ")lua") +
            toBase58Str(addedId) + R"lua(", name = "added", parent = ")lua" +
            toBase58Str(lib->id) + R"lua(" })
    end)
    ctx.output.write("result.txt", tostring(corpus.add == nil) .. " " .. tostring(added))
end)
)lua";
        ScopedTempDirectory td("mrdocs-dom-corpus-readonly-gen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        std::string const scriptPath = files::appendPath(td.path(), "gen.lua");
        BOOST_TEST(files::writeFileText(scriptPath, lua).has_value());
        Expected<LoadedExtensions> loaded =
            loadLuaExtensions(scriptPath, built.reporter);
        BOOST_TEST(loaded.has_value());
        MRDOCS_CHECK_OR(loaded);
        Generator const* generator = nullptr;
        for (std::unique_ptr<Generator> const& g : loaded->generators)
        {
            if (g->id() == "read-only")
            {
                generator = g.get();
            }
        }
        BOOST_TEST(generator != nullptr);
        MRDOCS_CHECK_OR(generator);
        Config config = built.project->config;
        config.output = outDir;
        BOOST_TEST(generator->build(corpus, config, built.reporter).has_value());
        Expected<std::string> const result =
            files::getFileText(files::appendPath(outDir, "result.txt"));
        BOOST_TEST(result.has_value());
        if (result)
        {
            BOOST_TEST(*result == "true false");
        }
        BOOST_TEST(!corpus.exists(addedId));
        BOOST_TEST(corpus.size() == size);
    }

    /*  Run the tests of the suite.
    */
    void
    run()
    {
        testSymbolWrites();
        testSetOperations();
        testWrongArguments();
        testErrorInForEach();
        testScripts();
        testLoops();
        testSameObjects();
        testObjectsOfOneSymbol();
        testWritesOfOwnKeys();
        testDeletedSymbolStaysGone();
        testKeptElement();
        testReusedAddress();
        testThreads();
        testKeptCorpus();
        testInvalidatedCorpus();
        testGlobalNamespaceOfScripts();
        testReadOnlyCorpus();
    }
};

TEST_SUITE(
    CorpusObjectTest,
    "clang.mrdocs.detail.Corpus.CorpusObject");

} // mrdocs
