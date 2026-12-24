//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Config.hpp>
#include <mrdocs/Config/ReferenceDirectories.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Extensions/ExtensionRegistry.hpp>
#include <mrdocs/Extensions/JsBinding.hpp>
#include <mrdocs/Extensions/LoadedExtensions.hpp>
#include <mrdocs/Extensions/LuaBinding.hpp>
#include <mrdocs/Generator.hpp>
#include <mrdocs/Generators/script/OutputSink.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Filesystem/Temp.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <test_suite/test_suite.hpp>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs::script {

namespace {

// A generator that writes the `ctx.outputPath` it receives.
constexpr std::string_view outputPathLua = R"lua(mrdocs.register_generator("keys", function(ctx)
    ctx.output.write("where.txt", ctx.outputPath)
end)
)lua";

// A module that loads three siblings, as `<name>.lua`, `<name>/init.lua` and
// a dotted name, and registers a generator named after what they return.
constexpr std::string_view requireInitLua = R"lua(local r = require('rules')
local p = require('pkg')
local ab = require('a.b')
mrdocs.register_generator(r.id .. p.id .. ab.id, function(ctx) end)
)lua";

// Write `content` to `dir`/`relative` (a UTF-8 path, '/' separators), making
// the directories the file needs.
void
writeUtf8File(
    std::string const& dir,
    std::string_view relative,
    std::string_view content)
{
    std::string const full = files::appendPath(dir, relative);
    BOOST_TEST(files::createDirectory(files::getParentDir(full)).has_value());
    BOOST_TEST(files::writeFileText(full, content).has_value());
}

// Count the non-overlapping occurrences of `needle` in `text`.
std::size_t
countOf(std::string_view text, std::string_view needle)
{
    std::size_t count = 0;
    std::size_t pos = text.find(needle);
    while (pos != std::string_view::npos)
    {
        ++count;
        pos = text.find(needle, pos + needle.size());
    }
    return count;
}

// One symbol kind whose fields reach types with names no other type
// shares, a type named like the fixed `Tagfile` definition, two `Text`
// types in different namespaces plus a global one, and two `Hidden`
// types whose qualified names coincide, since an anonymous namespace is
// transparent.
constexpr std::string_view schemaCorpusSource = R"CPP(
struct Text { int value; };

namespace mrdocs {

struct SymbolCommonBase {};
struct Plain { int value; };
struct Tagfile { int value; };
struct Hidden { int value; };

namespace a { struct Text { int value; }; }
namespace b { struct Text { int value; }; }

namespace {
struct Hidden { int value; };
struct Holder { Hidden hidden; };
}

struct OneSymbol : SymbolCommonBase
{
    Plain plain;
    Tagfile tagfile;
    ::Text global;
    a::Text first;
    b::Text second;
    ::mrdocs::Hidden named;
    Holder holder;
};

} // namespace mrdocs
)CPP";

// The definition names the corpus must get, one definition each.
constexpr std::string_view namedDefinitions[] = {
    "OneSymbol", "Plain", "Holder", "mrdocs.Tagfile", "a.Text", "b.Text", "Text"};

// The configuration of the schema tests, with absolute paths under `srcDir`.
// `addons` points back at `srcDir` only to satisfy the option's existence
// check; `addons-supplemental` names the addons of the MrDocs documentation,
// whose extensions hold schema.js.
std::string
schemaConfigYaml(std::string const& srcDir)
{
    return "source-root: " + srcDir + "\naddons: " + srcDir +
        "\naddons-supplemental:\n  - " MRDOCS_DOCS_ADDONS_DIR
        "\ninput:\n  - " + srcDir + "\n";
}

} // (anon)

// The script generator plumbing under test: `OutputSink` (the sandboxed
// file API a generator writes through), the `mrdocs.register_generator`
// loaders (`loadLuaExtensions` / `loadJsExtensions`, which turn a script
// into @ref Generator objects), and `ScriptGenerator::build` (which invokes
// a registered function with the `ctx` object and runs its whole emit). The
// generators run over a small real corpus built once for the whole suite;
// the source pulls in no headers, so extraction needs no toolchain resource
// directory.
struct ScriptGeneratorTest
{
    // The reporter the configurations, corpora and extensions of the test
    // report to, declared first so that it outlives them.
    report::Reporter reporter_;

    // Built once by setup() and shared by the generator tests. The source
    // tree is kept alive only for the build; the corpus does not reference
    // it afterwards.
    std::optional<Config> config_;
    std::optional<Corpus> corpus_;

    void
    setup()
    {
        ScopedTempDirectory src("mrdocs-scriptgen-src");
        BOOST_TEST(src);
        std::string const srcDir(src.path());
        std::string const srcFile = files::appendPath(srcDir, "input.cpp");
        BOOST_TEST(files::writeFileText(
            srcFile, "struct Widget {};\n")
                .has_value());

        // The configuration comes from a string that stands for a
        // `mrdocs.yml` in the source directory, which is not written, with
        // absolute paths so no config-relative placeholders need resolving.
        // `addons` points back at this directory only to satisfy the
        // option's existence check; extraction never reads it.
        std::string const configYaml =
            "source-root: " + srcDir + "\naddons: " + srcDir +
            "\ninput:\n  - " + srcDir + "\n";

        ReferenceDirectories dirs;
        dirs.cwd = srcDir;
        dirs.mrdocsRoot = srcDir;

        Config config;
        BOOST_TEST(Config::loadString(config, configYaml,
            files::appendPath(srcDir, "mrdocs.yml"), dirs, reporter_).has_value());

        Expected<Corpus> corpus = Corpus::build(config, reporter_);
        BOOST_TEST(corpus.has_value());
        if (corpus)
        {
            config_ = std::move(config);
            corpus_.emplace(std::move(corpus.value()));
        }
    }

    // Write `src` as a `.lua`/`.js` extension under `workDir`, load it, find
    // the generator it registered under `id`, and run it over the shared
    // corpus into `outDir` with `params` as `ctx.params`. The loaded engine
    // handle is held for the whole `build`, since a script generator keeps
    // only a weak reference to its VM.
    Expected<void>
    runRegisteredGenerator(
        std::string_view lang,
        std::string_view src,
        std::string_view id,
        std::string_view workDir,
        std::string_view outDir,
        dom::Object const& params = {})
    {
        bool const isLua = lang == "lua";
        std::string const scriptPath =
            files::appendPath(workDir, isLua ? "gen.lua" : "gen.js");
        BOOST_TEST(files::writeFileText(scriptPath, src).has_value());

        Expected<LoadedExtensions> loaded = isLua ? loadLuaExtensions(scriptPath, reporter_) : loadJsExtensions(scriptPath, reporter_);
        if (!loaded)
        {
            return Unexpected(loaded.error());
        }

        Generator const* gen = nullptr;
        for (std::unique_ptr<Generator> const& g : loaded->generators)
        {
            if (g->id() == id)
            {
                gen = g.get();
            }
        }
        if (!gen)
        {
            return Unexpected(Error("no generator registered under this id"));
        }

        Config config = *config_;
        config.output = std::string(outDir);
        if (!params.empty())
        {
            config.generatorOptions[std::string(id)] = params;
        }
        return gen->build(*corpus_, config, reporter_);
    }

    //
    // OutputSink
    //

    void
    testSinkWritesUnderRoot()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        OutputSink sink(td.path());
        // A nested relative path is created and written.
        BOOST_TEST(sink.write("a/b/out.txt", "hello").has_value());
        Expected<std::string> got =
            files::getFileText(files::appendPath(td.path(), "a", "b", "out.txt"));
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(*got == "hello");
        }
    }

    void
    testSinkAppends()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        OutputSink sink(td.path());
        std::string const file = files::appendPath(td.path(), "streamed.txt");
        // The first write truncates; subsequent appends accumulate, so a large
        // artifact can be streamed in chunks.
        BOOST_TEST(sink.write("streamed.txt", "one").has_value());
        BOOST_TEST(sink.write("streamed.txt", "-two", true).has_value());
        BOOST_TEST(sink.write("streamed.txt", "-three", true).has_value());
        Expected<std::string> got = files::getFileText(file);
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(*got == "one-two-three");
        }
        // A plain (non-append) write truncates what the appends built.
        BOOST_TEST(sink.write("streamed.txt", "fresh").has_value());
        got = files::getFileText(file);
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(*got == "fresh");
        }
    }

    void
    testSinkRejectsAbsolutePath()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        OutputSink sink(td.path());
        // An absolute path is rejected even when it points inside root.
        std::string const abs = files::appendPath(td.path(), "x.txt");
        BOOST_TEST(!sink.write(abs, "no").has_value());
    }

    void
    testSinkRejectsEscape()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        OutputSink sink(td.path());
        // A path that climbs out of the output directory is rejected.
        BOOST_TEST(!sink.write("../escaped.txt", "no").has_value());
    }

    //
    // ScriptGenerator::build
    //

    void
    testLuaGeneratorWrites()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        Expected<void> ran = runRegisteredGenerator("lua", R"LUA(
mrdocs.register_generator("selftest", function(ctx)
  ctx.output.write("from-lua.txt", "hello from lua")
end)
)LUA", "selftest", td.path(), outDir);
        BOOST_TEST(ran.has_value());
        Expected<std::string> got =
            files::getFileText(files::appendPath(outDir, "from-lua.txt"));
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(*got == "hello from lua");
        }
    }

    void
    testJsGeneratorWrites()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        Expected<void> ran = runRegisteredGenerator("js", R"JS(
mrdocs.register_generator("selftest", function(ctx) {
  ctx.output.write("from-js.txt", "hello from js");
});
)JS", "selftest", td.path(), outDir);
        BOOST_TEST(ran.has_value());
        Expected<std::string> got =
            files::getFileText(files::appendPath(outDir, "from-js.txt"));
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(*got == "hello from js");
        }
    }

    void
    testGeneratorReceivesConfig()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        // `ctx.config` is the resolved configuration; `multipage` defaults
        // to true.
        Expected<void> ran = runRegisteredGenerator("lua", R"LUA(
mrdocs.register_generator("selftest", function(ctx)
  ctx.output.write("config.txt", tostring(ctx.config.multipage))
end)
)LUA", "selftest", td.path(), outDir);
        BOOST_TEST(ran.has_value());
        Expected<std::string> got =
            files::getFileText(files::appendPath(outDir, "config.txt"));
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(*got == "true");
        }
    }

    void
    testGeneratorReceivesParams()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        // `ctx.params` is the generator's own `generator-options.<id>` block.
        dom::Object params;
        params.set("greeting", "hi from params");
        Expected<void> ran = runRegisteredGenerator("lua", R"LUA(
mrdocs.register_generator("selftest", function(ctx)
  ctx.output.write("params.txt", ctx.params.greeting)
end)
)LUA", "selftest", td.path(), outDir, params);
        BOOST_TEST(ran.has_value());
        Expected<std::string> got =
            files::getFileText(files::appendPath(outDir, "params.txt"));
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(*got == "hi from params");
        }
    }

    void
    testGeneratorIteratesCorpus()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        // `ctx.corpus.symbols` is iterable; over this corpus it yields the
        // global namespace plus the extracted `Widget`.
        Expected<void> ran = runRegisteredGenerator("lua", R"LUA(
mrdocs.register_generator("selftest", function(ctx)
  local parts = {}
  for _, sym in ipairs(ctx.corpus.symbols) do
    parts[#parts + 1] = sym.name
  end
  ctx.output.write("index.txt", table.concat(parts, ","))
end)
)LUA", "selftest", td.path(), outDir);
        BOOST_TEST(ran.has_value());
        Expected<std::string> got =
            files::getFileText(files::appendPath(outDir, "index.txt"));
        BOOST_TEST(got.has_value());
        if (got)
        {
            BOOST_TEST(got->find("Widget") != std::string::npos);
        }
    }

    void
    testWriteEscapeIsError()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        // A write that escapes the output directory fails in the sink, and
        // the failure surfaces back through the script as a build error.
        Expected<void> ran = runRegisteredGenerator("lua", R"LUA(
mrdocs.register_generator("selftest", function(ctx)
  ctx.output.write("../escaped.txt", "no")
end)
)LUA", "selftest", td.path(), outDir);
        BOOST_TEST(!ran.has_value());
    }

    void
    testGeneratorErrorIsReported()
    {
        ScopedTempDirectory td("mrdocs-scriptgen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        // An error raised inside the generator is reported, not swallowed.
        Expected<void> ran = runRegisteredGenerator("lua", R"LUA(
mrdocs.register_generator("selftest", function(ctx)
  error("boom")
end)
)LUA", "selftest", td.path(), outDir);
        BOOST_TEST(!ran.has_value());
    }

    // The `ctx.outputPath` of a script generator, and the directory its
    // `ctx.output` writes to, are the location getGeneratorOutputPath
    // resolves: the `output` of its own options when it has one, and a
    // directory named after its id when several generators run.
    void
    testOutputPath()
    {
        for (bool const perGenerator : {true, false})
        {
            ScopedTempDirectory td("mrdocs-scriptgen");
            BOOST_TEST(td);
            std::string const scriptPath =
                files::appendPath(td.path(), "path.lua");
            BOOST_TEST(files::writeFileText(scriptPath, outputPathLua)
                    .has_value());
            Expected<LoadedExtensions> loaded =
                loadLuaExtensions(scriptPath, reporter_);
            BOOST_TEST(loaded.has_value());
            if (!loaded)
            {
                return;
            }
            Generator const* generator = nullptr;
            for (std::unique_ptr<Generator> const& g : loaded->generators)
            {
                if (g->id() == "keys")
                {
                    generator = g.get();
                }
            }
            BOOST_TEST(generator != nullptr);
            if (!generator)
            {
                return;
            }
            std::string const out = files::appendPath(td.path(), "out");
            std::string const custom = files::appendPath(out, "custom");
            Config config = *config_;
            config.output = out;
            if (perGenerator)
            {
                dom::Object options;
                options.set("output", custom);
                config.generatorOptions["keys"] = options;
            }
            else
            {
                config.generator.values = {"html", "keys"};
            }
            BOOST_TEST(generator->build(*corpus_, config, reporter_).has_value());
            std::string const expected =
                getGeneratorOutputPath(*generator, config);
            std::string const want = perGenerator ? files::normalizePath(custom) : files::appendPath(files::normalizePath(out), "keys");
            BOOST_TEST(expected == want);
            auto const where = files::getFileText(
                files::appendPath(expected, "where.txt"));
            BOOST_TEST(where.has_value());
            BOOST_TEST(where.value_or("") == expected);
        }
    }

    //
    // mrdocs.register_generator: the script bindings
    //

    void
    testRegisterGeneratorLua()
    {
        ScopedTempDirectory td("mrdocs-reggen");
        BOOST_TEST(td);
        // A Lua extension that registers a generator leaves it loadable and
        // findable by its id.
        std::string const script = files::appendPath(td.path(), "gen.lua");
        BOOST_TEST(files::writeFileText(
            script,
            "mrdocs.register_generator(\"my-gen\", function(ctx) end)\n")
                .has_value());
        Expected<LoadedExtensions> loaded = loadLuaExtensions(script, reporter_);
        BOOST_TEST(loaded.has_value());
        if (loaded)
        {
            BOOST_TEST(loaded->generators.size() == 1u);
            if (!loaded->generators.empty())
            {
                BOOST_TEST(loaded->generators.front()->id() == "my-gen");
            }
        }
    }

    void
    testLuaRequireUnderNonAsciiRoot()
    {
        ScopedTempDirectory td("mrdocs-reggen");
        BOOST_TEST(td);
        // The extension directory has characters outside the ANSI code
        // page. `require` finds <name>.lua, <name>/init.lua and a dotted
        // name as a nested path, and a module the directory lacks is an
        // error that names what was tried.
        std::string const dir =
            files::appendPath(td.path(), "ext-\xC3\xA9\xE6\x97\xA5\xE6\x9C\xAC");
        writeUtf8File(dir, "conv/rules.lua", "return { id = 'one' }\n");
        writeUtf8File(dir, "conv/pkg/init.lua", "return { id = 'two' }\n");
        writeUtf8File(dir, "conv/a/b.lua", "return { id = 'three' }\n");
        writeUtf8File(dir, "conv/init.lua", requireInitLua);
        std::string const conv = files::appendPath(dir, "conv");
        Expected<LoadedExtensions> loaded = loadLuaExtensions(
            files::appendPath(conv, "init.lua"), reporter_, conv);
        BOOST_TEST(loaded.has_value());
        if (loaded)
        {
            BOOST_TEST(loaded->generators.size() == 1u);
            if (!loaded->generators.empty())
            {
                BOOST_TEST(loaded->generators.front()->id() == "onetwothree");
            }
        }

        writeUtf8File(dir, "conv/missing.lua", "require('nowhere')\n");
        Expected<LoadedExtensions> missing = loadLuaExtensions(
            files::appendPath(conv, "missing.lua"), reporter_, conv);
        BOOST_TEST(!missing.has_value());
    }

    void
    testRegisterGeneratorJs()
    {
        ScopedTempDirectory td("mrdocs-reggen");
        BOOST_TEST(td);
        // The JavaScript counterpart.
        std::string const script = files::appendPath(td.path(), "gen.js");
        BOOST_TEST(files::writeFileText(
            script,
            "mrdocs.register_generator(\"my-gen\", function(ctx) {});\n")
                .has_value());
        Expected<LoadedExtensions> loaded = loadJsExtensions(script, reporter_);
        BOOST_TEST(loaded.has_value());
        if (loaded)
        {
            BOOST_TEST(loaded->generators.size() == 1u);
            if (!loaded->generators.empty())
            {
                BOOST_TEST(loaded->generators.front()->id() == "my-gen");
            }
        }
    }

    void
    testRegisterNothingIsEmpty()
    {
        ScopedTempDirectory td("mrdocs-reggen");
        BOOST_TEST(td);
        // A script that registers nothing loads without error and yields no
        // generators or transforms.
        std::string const script = files::appendPath(td.path(), "gen.lua");
        BOOST_TEST(files::writeFileText(
            script, "local unused = 1\n")
                .has_value());
        Expected<LoadedExtensions> loaded = loadLuaExtensions(script, reporter_);
        BOOST_TEST(loaded.has_value());
        if (loaded)
        {
            BOOST_TEST(loaded->generators.empty());
            BOOST_TEST(loaded->transforms.empty());
        }
    }

    void
    run()
    {
        setup();

        testSinkWritesUnderRoot();
        testSinkAppends();
        testSinkRejectsAbsolutePath();
        testSinkRejectsEscape();

        testLuaGeneratorWrites();
        testJsGeneratorWrites();
        testGeneratorReceivesConfig();
        testGeneratorReceivesParams();
        testGeneratorIteratesCorpus();
        testWriteEscapeIsError();
        testGeneratorErrorIsReported();
        testOutputPath();

        testRegisterGeneratorLua();
        testLuaRequireUnderNonAsciiRoot();
        testRegisterGeneratorJs();
        testRegisterNothingIsEmpty();
    }
};

TEST_SUITE(
    ScriptGeneratorTest,
    "clang.mrdocs.script.ScriptGenerator");

// The `schema` generator (docs/mrdocs/extensions/schema.js) names each
// definition after the type it reflects and qualifies the names that
// collide. MrDocs's own types never collide, so the committed schemas
// cannot show how a collision is resolved; this suite runs the generator
// over a corpus whose types do.
struct SchemaGeneratorTest
{
    // The reporter the configuration, corpus and extensions report to,
    // declared first so that it outlives them.
    report::Reporter reporter_;

    // Built once by setup() and shared by the tests.
    std::optional<Config> config_;
    std::optional<Corpus> corpus_;
    std::optional<ExtensionRegistry> extensions_;

    void
    setup()
    {
        ScopedTempDirectory src("mrdocs-schemagen-src");
        BOOST_TEST(src);
        std::string const srcDir(src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(srcDir, "input.cpp"), schemaCorpusSource)
                .has_value());
        ReferenceDirectories dirs;
        dirs.cwd = srcDir;
        dirs.mrdocsRoot = srcDir;
        Config config;
        BOOST_TEST(Config::loadString(config, schemaConfigYaml(srcDir),
            files::appendPath(srcDir, "mrdocs.yml"), dirs, reporter_).has_value());
        Expected<Corpus> corpus = Corpus::build(config, reporter_);
        BOOST_TEST(corpus.has_value());
        if (corpus)
        {
            config_ = std::move(config);
            corpus_.emplace(std::move(corpus.value()));
            loadExtensions();
        }
    }

    // Load the extension scripts the config names, schema.js among them.
    void
    loadExtensions()
    {
        Expected<ExtensionRegistry> extensions =
            ExtensionRegistry::load(*config_, reporter_);
        BOOST_TEST(extensions.has_value());
        if (extensions)
        {
            extensions_.emplace(std::move(*extensions));
        }
    }

    // Run the `schema` generator into `outDir` for the one artifact `only`
    // names (`rng` or `json`).
    bool
    runSchema(std::string const& only, std::string const& outDir)
    {
        bool ran = false;
        Generator const* gen =
            extensions_ ? extensions_->generators().find("schema") : nullptr;
        if (gen)
        {
            Config config = *config_;
            config.output = outDir;
            dom::Object params;
            params.set("only", only);
            config.generatorOptions[std::string("schema")] = params;
            ran = gen->build(*corpus_, config, reporter_).has_value();
        }
        return ran;
    }

    // The text of the artifact `file` the `schema` generator writes for
    // `only`, or an empty string if it could not run.
    std::string
    emit(std::string const& only, std::string_view file)
    {
        std::string text;
        ScopedTempDirectory td("mrdocs-schemagen");
        BOOST_TEST(td);
        std::string const outDir = files::appendPath(td.path(), "out");
        BOOST_TEST(runSchema(only, outDir));
        Expected<std::string> got =
            files::getFileText(files::appendPath(outDir, "generators", file));
        BOOST_TEST(got.has_value());
        if (got)
        {
            text = *got;
        }
        return text;
    }

    void
    testRngDefinitionNames()
    {
        std::string const rng = emit("rng", "mrdocs.rng");
        for (std::string_view name : namedDefinitions)
        {
            std::string const define =
                "<define name=\"" + std::string(name) + "\">";
            BOOST_TEST(countOf(rng, define) == 1u);
        }
        // The fixed definition keeps its name.
        BOOST_TEST(countOf(rng, "<define name=\"Tagfile\">") == 1u);
        // The two `Hidden` types keep `S_<id>`.
        BOOST_TEST(countOf(rng, "<define name=\"S_") == 2u);
    }

    void
    testJsonDefinitionNames()
    {
        std::string const json = emit("json", "mrdocs.schema.json");
        for (std::string_view name : namedDefinitions)
        {
            std::string const key = "\n    \"" + std::string(name) + "\": {";
            BOOST_TEST(countOf(json, key) == 1u);
        }
        BOOST_TEST(countOf(json, "\n    \"S_") == 2u);
    }

    void
    run()
    {
        setup();

        testRngDefinitionNames();
        testJsonDefinitionNames();
    }
};

TEST_SUITE(
    SchemaGeneratorTest,
    "clang.mrdocs.script.SchemaGenerator");

} // namespace mrdocs::script
