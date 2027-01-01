//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom/OverlayObject.hpp>
#include <mrdocs/Extensions/ExtensionRegistry.hpp>
#include <mrdocs/Extensions/GeneratorExtensionContext.hpp>
#include <mrdocs/Extensions/TransformExtensionContext.hpp>
#include <mrdocs/Generator.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/DescribedToDom/CachedDescribedObjectProxyAdapter.hpp>
#include <mrdocs/Support/DescribedToDom/ContextFunctions.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <mrdocs/Support/Report/ReportDom.hpp>
#include <mrdocs/Transform.hpp>
#include <test_suite/test_suite.hpp>
#include "../../TestProject.hpp"
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs {

namespace {

// A transform and a generator that only name the context they stand for.
class NamedTransform final
    : public Transform
{
public:
    std::string_view
    id() const noexcept override
    {
        return "named";
    }

    Expected<void>
    apply(Corpus&, Config const&, report::Reporter&) const override
    {
        return {};
    }
};

class NamedGenerator final
    : public Generator
{
public:
    std::string_view
    id() const noexcept override
    {
        return "named";
    }

    std::string_view
    displayName() const noexcept override
    {
        return "Named";
    }

    std::string_view
    fileExtension() const noexcept override
    {
        return "txt";
    }

    Expected<void>
    build(Corpus const&, Config const&, report::Reporter&) const override
    {
        return {};
    }
};

// Two transforms: `saver` keeps its `ctx` in a global, and `reader` renames
// `Widget` to the `tag` of the saved `ctx.params`, which it can read only if
// the kept `ctx` is still alive.
constexpr std::string_view keepLua = R"lua(mrdocs.register_transform("saver", function(ctx)
    saved = ctx
end)
mrdocs.register_transform("reader", function(ctx)
    local tag = saved.params.tag .. saved.config.output:sub(1, 0)
    for _, sym in pairs(ctx.corpus) do
        if sym.name == "Widget" then sym.name = tag end
    end
end)
)lua";

constexpr std::string_view keepJs = R"js(var saved;
mrdocs.register_transform("saver", function(ctx) { saved = ctx; });
mrdocs.register_transform("reader", function(ctx) {
    var tag = saved.params.tag + saved.config.output.slice(0, 0);
    for (var sym of ctx.corpus) {
        if (sym.name === "Widget") { sym.name = tag; }
    }
});
)js";

} // (anon)

using TransformExtensionContextProxyAdapter =
    CachedDescribedObjectProxyAdapter<TransformExtensionContext>;

using GeneratorExtensionContextProxyAdapter =
    CachedDescribedObjectProxyAdapter<GeneratorExtensionContext>;

// The object a script receives as `ctx`: the keys added by hand overlaid on a
// described context, in Lua and in JavaScript.
struct CachedDescribedObjectProxyAdapterTest
{
    // The reporter the configurations, corpora and extensions of the test
    // report to, declared first so that it outlives them.
    report::Reporter reporter_;

    std::optional<TestProject> project_;
    Config const* config_ = nullptr;

    void
    setup(std::string_view scriptName, std::string_view script)
    {
        project_.emplace(makeTestProject(
            "mrdocs-ctx", {{scriptName, script}}, reporter_));
        config_ = &project_->config;
    }

    // The object has no `$meta` key: it is not listed, it does not exist and
    // reading it gives an undefined value. The other keys stay.
    static void
    expectNoMetaKey(dom::Value const& value)
    {
        BOOST_TEST(value.isObject());
        if (!value.isObject())
        {
            return;
        }
        dom::Object ctx = value.getObject();
        BOOST_TEST(!ctx.exists("$meta"));
        BOOST_TEST(ctx.get("$meta").isUndefined());
        bool listed = false;
        bool hasCorpus = false;
        ctx.visit([&](dom::String key, dom::Value const&)
            {
                listed = listed || key.get() == "$meta";
                hasCorpus = hasCorpus || key.get() == "corpus";
                return true; });
        BOOST_TEST(!listed);
        BOOST_TEST(hasCorpus);
        BOOST_TEST(ctx.exists("corpus"));
    }

    void
    testNoMetaKey()
    {
        setup("meta.lua", "");
        Expected<Corpus> corpus = Corpus::build(*config_, reporter_);
        BOOST_TEST(corpus.has_value());
        if (!corpus)
        {
            return;
        }
        TransformExtensionContext const transform = makeTransformExtensionContext(
            NamedTransform(), *corpus, *config_, reporter_);
        auto const state = makeContextState("the test has ended");
        // The keys added by hand come first, and one that shadows a described
        // field is listed once, with the value added by hand.
        auto const makeExtras = [&]
        {
            dom::Object extras;
            extras.set("report", reportDom(reporter_));
            extras.set("corpus", 1);
            return extras;
        };
        dom::Value const transformCtx(dom::overlayObject(
            makeExtras(),
            dom::newObject<ObjectProxy<TransformExtensionContextProxyAdapter>>(
                TransformExtensionContextProxyAdapter(transform, state))));
        expectNoMetaKey(transformCtx);
        expectExtrasFirst(transformCtx);
        GeneratorExtensionContext const generator = makeGeneratorExtensionContext(
            NamedGenerator(), *corpus, *config_, reporter_);
        dom::Value const generatorCtx(dom::overlayObject(
            makeExtras(),
            dom::newObject<ObjectProxy<GeneratorExtensionContextProxyAdapter>>(
                GeneratorExtensionContextProxyAdapter(generator, state))));
        expectNoMetaKey(generatorCtx);
        expectExtrasFirst(generatorCtx);
    }

    static void
    expectExtrasFirst(dom::Value const& value)
    {
        BOOST_TEST(value.isObject());
        if (!value.isObject())
        {
            return;
        }
        dom::Object const ctx = value.getObject();
        std::vector<std::string> keys;
        ctx.visit([&](dom::String key, dom::Value const&)
            {
                keys.push_back(std::string(key.get()));
                return true; });
        BOOST_TEST(keys.size() >= 2u);
        if (keys.size() >= 2u)
        {
            BOOST_TEST(keys[0] == "report");
            BOOST_TEST(keys[1] == "corpus");
        }
        BOOST_TEST(std::count(keys.begin(), keys.end(), "corpus") == 1);
        BOOST_TEST(ctx.size() == keys.size());
        BOOST_TEST(ctx.get("corpus").isInteger());
    }

    // A script may keep `ctx` in a global and read it in a later call, after
    // the call that received it has returned.
    void
    testKeptContext()
    {
        for (bool const lua : {true, false})
        {
            setup(lua ? "keep.lua" : "keep.js", lua ? keepLua : keepJs);
            Expected<Corpus> corpus = Corpus::build(*config_, reporter_);
            BOOST_TEST(corpus.has_value());
            if (!corpus)
            {
                return;
            }
            Config config = *config_;
            dom::Object options;
            options.set("tag", "kept");
            config.transformOptions["saver"] = options;
            ExtensionRegistry registry;
            BOOST_TEST(registry.loadExtensions(config, reporter_).has_value());
            BOOST_TEST(registry.applyTransforms(*corpus, config, reporter_).has_value());
            bool renamed = false;
            for (Symbol const& symbol : *corpus)
            {
                renamed = renamed || symbol.Name == "kept";
            }
            BOOST_TEST(renamed);
        }
    }

    // Two transforms and two generators keep every part of `ctx`. The second
    // transform can use it, and the generators get an error for each part
    void
    testInvalidatedContext()
    {
        std::string_view const lua = R"lua(
local kept, names, written
local function save(ctx)
    local parts = { ctx = ctx, config = ctx.config, params = ctx.params,
        report = ctx.report, warn = ctx.report.info,
        inputs = ctx.config.input }
    if ctx.output then
        parts.output, parts.write = ctx.output, ctx.output.write
        parts.stringify, parts.path = ctx.stringify, ctx.outputPath
    end
    return parts
end
local function fails(path, reason, f)
    local ok, message = pcall(f)
    message = tostring(message)
    assert(not ok, path .. " is no error")
    assert(message:find(path .. ": this ctx is no longer valid, because " .. reason, 1, true), message)
end
local function check(parts, reason)
    fails("ctx.params", reason, function() return parts.ctx.params end)
    fails("ctx.config.sourceRoot", reason, function() return parts.config.sourceRoot end)
    fails("ctx.params.values", reason, function() for _ in pairs(parts.params) do end end)
    fails("ctx.params.late", reason, function() parts.params.late = 1 end)
    fails("array", reason, function() return #parts.inputs end)
    fails("ctx.report.warn", reason, function() parts.report.warn("late") end)
    fails("ctx.report.info", reason, function() return parts.warn("late") end)
end
mrdocs.register_transform("keep", function(ctx)
    assert(ctx.config == ctx.config and ctx.report.warn == ctx.report.warn, "same object")
    kept, names = save(ctx), ctx.params.names
    assert(#names == 2, "params")
end)
mrdocs.register_transform("use", function(ctx)
    assert(kept.ctx.config.sourceRoot == ctx.config.sourceRoot, "config")
    assert(kept.ctx.config.equals(ctx.config), "the same configuration")
    assert(names[1] == "a", "list")
    kept.warn("fine")
end)
mrdocs.register_generator("one", function(ctx)
    check(kept, "the transforms have ended")
    assert(#names == 2, "data of a transform")
    kept, written = save(ctx), ctx.params
    ctx.params.out, ctx.params.self = ctx.output, ctx.params
    assert(ctx.params.self == ctx.params, "cycle")
    assert(ctx.stringify(ctx.params):find("recursive"), "text of a cycle")
    kept.write("one.txt", kept.stringify({ a = 1 }))
end)
mrdocs.register_generator("two", function(ctx)
    local reason = "its generator has ended"
    check(kept, reason)
    fails("ctx.output.append", reason, function() kept.output.append("late.txt", "") end)
    fails("ctx.output.write", reason, function() kept.write("late.txt", "") end)
    fails("ctx.stringify", reason, function() return kept.stringify(1) end)
    fails("ctx.params.out", reason, function() return written.out end)
    fails("ctx.output.write", reason, function() ctx.config.generatorOptions.one.out.write("late.txt", "") end)
    assert(type(kept.path) == "string", "a string is a copy")
    kept.write("late.txt", "")
end)
)lua";
        std::string_view const js = R"js(
let kept, names, written;
const assert = (ok, what) => { if (!ok) throw new Error(what); };
const save = (ctx) => {
    const parts = { ctx, config: ctx.config, params: ctx.params,
        report: ctx.report, warn: ctx.report.info,
        inputs: ctx.config.input };
    if (ctx.output) {
        Object.assign(parts, { output: ctx.output, write: ctx.output.write,
            stringify: ctx.stringify, path: ctx.outputPath });
    }
    return parts;
};
const fails = (path, reason, f) => {
    let message;
    try { f(); } catch (e) { message = String(e); }
    assert(message !== undefined, path + " is no error");
    assert(message.includes(path + ": this ctx is no longer valid, because " + reason), message);
};
const check = (parts, reason) => {
    fails("ctx.params", reason, () => parts.ctx.params);
    fails("ctx.config.sourceRoot", reason, () => parts.config.sourceRoot);
    fails("ctx.params", reason, () => Object.keys(parts.params));
    fails("ctx.params.names", reason, () => "names" in parts.params);
    fails("ctx.params.late", reason, () => { parts.params.late = 1; });
    fails("ctx", reason, () => Object.keys(parts.ctx));
    fails("ctx.params", reason, () => "params" in parts.ctx);
    fails("array", reason, () => parts.inputs.length);
    fails("ctx.report.warn", reason, () => parts.report.warn("late"));
    fails("ctx.report.info", reason, () => parts.warn("late"));
};
mrdocs.register_transform("keep", (ctx) => {
    assert(ctx.config === ctx.config && ctx.report.warn === ctx.report.warn, "same object");
    kept = save(ctx);
    names = ctx.params.names;
    assert(names.length === 2, "params");
});
mrdocs.register_transform("use", (ctx) => {
    assert(kept.ctx.config.sourceRoot === ctx.config.sourceRoot, "config");
    assert(kept.ctx.config.equals(ctx.config), "the same configuration");
    assert([...names].join() === "a,b", "list");
    kept.warn("fine");
});
mrdocs.register_generator("one", (ctx) => {
    check(kept, "the transforms have ended");
    assert(names.length === 2, "data of a transform");
    kept = save(ctx);
    written = ctx.params;
    ctx.params.out = ctx.output;
    ctx.params.self = ctx.params;
    assert(ctx.params.self === ctx.params, "cycle");
    assert(ctx.stringify(ctx.params).includes("recursive"), "text of a cycle");
    kept.write("one.txt", kept.stringify({ a: 1 }));
});
mrdocs.register_generator("two", (ctx) => {
    const reason = "its generator has ended";
    check(kept, reason);
    fails("ctx.output.append", reason, () => kept.output.append("late.txt", ""));
    fails("ctx.output.write", reason, () => kept.write("late.txt", ""));
    fails("ctx.stringify", reason, () => kept.stringify(1));
    fails("ctx.params.out", reason, () => written.out);
    fails("ctx.output.write", reason, () => ctx.config.generatorOptions.one.out.write("late.txt", ""));
    assert(typeof kept.path === "string", "a string is a copy");
    kept.write("late.txt", "");
});
)js";
        for (auto const& [name, text] : {
                 std::pair<std::string_view, std::string_view>{"kept.lua", lua},
                 std::pair<std::string_view, std::string_view>{"kept.js", js}})
        {
            report::Reporter reporter;
            reporter.setMinimumLevel(report::Level::fatal);
            TestProject project =
                makeTestProject("mrdocs-context", {{name, text}}, reporter);
            Config& config = project.config;
            dom::Object options;
            options.set("names", dom::Array(std::vector<dom::Value>{"a", "b"}));
            config.transformOptions["keep"] = options;
            config.generatorOptions["one"] = dom::Object();
            Expected<Corpus> corpus = Corpus::build(config, reporter);
            BOOST_TEST(corpus.has_value());
            MRDOCS_CHECK_OR_CONTINUE(corpus);
            ExtensionRegistry registry;
            BOOST_TEST(registry.loadExtensions(config, reporter).has_value());
            BOOST_TEST(registry.applyTransforms(
                *corpus, config, reporter).has_value());
            Generator const* const one = registry.generators().find("one");
            Generator const* const two = registry.generators().find("two");
            BOOST_TEST((one && two));
            MRDOCS_CHECK_OR_CONTINUE(one && two);
            BOOST_TEST(one->build(*corpus, config, reporter).has_value());
            Expected<void> const ended = two->build(*corpus, config, reporter);
            BOOST_TEST(!ended.has_value());
            BOOST_TEST((!ended && ended.error().reason().find(
                "ctx.output.write: this ctx is no longer valid") !=
                std::string::npos));
            // The script put `ctx.params` inside itself, and a DOM object in
            // such a cycle is never freed
            config.generatorOptions["one"].set("self", nullptr);
        }
    }

    void
    run()
    {
        testKeptContext();
        testInvalidatedContext();
        testNoMetaKey();
    }
};

TEST_SUITE(
    CachedDescribedObjectProxyAdapterTest,
    "clang.mrdocs.Support.DescribedToDom.CachedDescribedObjectProxyAdapter");

} // mrdocs
