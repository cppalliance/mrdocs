//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "HandlebarsGenerator.hpp"
#include <mrdocs/Support/Generator.hpp>
#include <mrdocs/Support/RawOstream.hpp>
#include "AddonPaths.hpp"
#include "Builder.hpp"
#include "HandlebarsURLGenerator.hpp"
#include "MultiPageVisitor.hpp"
#include "SinglePageVisitor.hpp"
#include "TagfileWriter.hpp"
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
#include <string_view>
#include <vector>

namespace mrdocs::hbs {

namespace {

/// Default filename for the main MrDocs stylesheet.
constexpr std::string_view defaultStylesheetName = "mrdocs-default.css";

/// Default filename for the syntax highlighting stylesheet.
constexpr std::string_view defaultHighlightStylesheetName = "mrdocs-highlight.css";

/// CDN URL for highlight.js library used for syntax highlighting.
constexpr std::string_view highlightJsCdn =
    "https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/highlight.min.js";

/** Creates an escape function bound to a generator.

    Returns a callable that delegates to the generator's escape method.
    Used by Handlebars to escape output strings according to the
    output format (e.g., HTML escaping for HTML output).

    @param gen The generator providing the escape implementation.
    @return A function suitable for use as a Handlebars escape function.
*/
std::function<void(handlebars::OutputRef&, std::string_view)>
createEscapeFn(HandlebarsGenerator const& gen)
{
    return [&gen](handlebars::OutputRef out, std::string_view str) {
        return gen.escape(out, str);
    };
}

/** Creates an executor group with Builder instances for parallel rendering.

    Initializes one Builder per thread in the thread pool. Each Builder
    has its own Handlebars instance with registered templates, partials,
    and helpers, enabling lock-free parallel page generation.

    @param gen The generator providing escape function configuration.
    @param corpus The corpus the pages document.
    @param config The configuration of the generator.
    @param urlGenerator The URLs of the pages.
    @param options The other inputs of the templates.
    @param threadPool The threads that run the builders.
    @return An executor group ready for parallel rendering, or an error
            if Builder initialization fails.
*/
Expected<ExecutorGroup<Builder>>
createExecutors(
    HandlebarsGenerator const& gen,
    Corpus const& corpus,
    Config const& config,
    HandlebarsURLGenerator const& urlGenerator,
    BuilderOptions const& options,
    ThreadPool& threadPool)
{
    ExecutorGroup<Builder> group(threadPool);
    for(auto i = threadPool.getThreadCount(); i--;)
    {
        try
        {
           group.emplace(
               corpus, config, urlGenerator, options, createEscapeFn(gen));
        }
        catch(Exception const& ex)
        {
            return Unexpected(ex.error());
        }
    }
    return group;
}

/** Return where a generator writes its tagfile, or an empty string for none.

    A string `output-tagfile` in the options block of the generator wins over
    the global option. A relative value resolves against the folder of the
    generator, and an absolute one is used as given:

    @code{.cpp}
    // `output: out` and `output-tagfile: tags/lib.tag.xml`, with the
    // generators `html` and `adoc`, where `outputDir` is `out/html`
    Expected<std::string> path = tagfilePath(gen, config, params, outputDir);
    assert(*path == "out/html/tags/lib.tag.xml");
    @endcode

    Several generators would overwrite each other through a global value that
    is absolute or climbs out with `..`, so each takes the file name into its
    own folder.

    @param gen The generator, which an error names.
    @param config The configuration holding the global option.
    @param generatorOptions The generator's own options block.
    @param outputDir The folder the generator writes to.
*/
Expected<std::string>
tagfilePath(
    HandlebarsGenerator const& gen,
    Config const& config,
    dom::Object const& generatorOptions,
    std::string_view const outputDir)
{
    std::string value = config.outputTagfile;
    dom::Value const own = generatorOptions.get("output-tagfile");
    bool const global = own.isUndefined();
    if (!global)
    {
        MRDOCS_CHECK(own.isString() || own.isNull(), formatError(
            "`generator-options.{}.output-tagfile` option: expected a string",
            gen.id()));
        value = own.isNull()
            ? std::string()
            : std::string(own.getString().get());
    }
    if (value.empty())
    {
        return value;
    }
    if (global && config.generator.values.size() > 1)
    {
        std::filesystem::path const path =
            std::filesystem::path(value).lexically_normal();
        if (files::isAbsolute(value) || *path.begin() == "..")
        {
            value = std::string(files::getFileName(value));
        }
    }
    return files::normalizePath(files::makeAbsolute(value, outputDir));
}

/** Return the configuration with the `multipage` value of one generator.

    A Boolean `multipage` in the options block of the generator wins over the
    global option. The pages, their links, the templates and the tagfile all
    read this copy, so they agree on where a symbol is documented:

    @code{.yaml}
    multipage: true
    generator-options:
      html:
        multipage: false # links are `#lib-A`, not `/lib/A.html`
    @endcode

    @param config The configuration holding the global option.
    @param gen The generator, named in the error.
    @param generatorOptions The generator's own options block.
    @return The configuration, or an error for a value that is no Boolean,
    such as the string `"false"`.
*/
Expected<Config>
withOwnMultipage(
    HandlebarsGenerator const& gen,
    Config config,
    dom::Object const& generatorOptions)
{
    dom::Value const own = generatorOptions.get("multipage");
    MRDOCS_CHECK_OR(!own.isUndefined() && !own.isNull(), config);
    MRDOCS_CHECK(own.isBoolean(), formatError(
        "`generator-options.{}.multipage` option: expected a Boolean",
        gen.id()));
    config.multipage = own.getBool();
    return config;
}

} // (anon)

//------------------------------------------------
//
// HandlebarsGenerator
//
//------------------------------------------------

HandlebarsGenerator::
HandlebarsGenerator(
    std::string const& id,
    std::string const& fileExtension,
    std::string const& displayName,
    EscapeMap escapeMap,
    std::string extends,
    std::vector<std::string> formatChain)
    : id_(id)
    , fileExtension_(fileExtension)
    , displayName_(displayName)
    , extends_(std::move(extends))
    , formatChain_(std::move(formatChain))
    , escapeMap_(std::move(escapeMap))
{
    if (formatChain_.empty())
    {
        formatChain_.push_back(id_);
    }
}

Expected<void>
HandlebarsGenerator::
build(
    Corpus const& corpus,
    Config const& globalConfig,
    report::Reporter& reporter) const
{
    dom::Object const params = getGeneratorParams(*this, globalConfig);
    MRDOCS_TRY(
        Config const config, withOwnMultipage(*this, globalConfig, params));
    // Resolve where this generator writes (a directory for a multi-page
    // render, a file or directory for a single document) from the config.
    std::string const outputPath = getGeneratorOutputPath(*this, config);

    // `dir` is the folder of the generator's output
    auto writeTagfile = [&](std::string_view dir) -> Expected<void>
    {
        MRDOCS_TRY(
            std::string const path,
            tagfilePath(*this, config, params, dir));
        MRDOCS_CHECK_OR(!path.empty(), {});
        return buildTagfile(path, corpus, config, reporter, params);
    };

    if (!config.multipage)
    {
        // Single document: write it to the resolved file (a directory
        // output becomes reference.<ext>), then the stylesheets and tagfile
        // beside it.
        MRDOCS_TRY(
            std::string const file,
            getSinglePageFullPath(outputPath, fileExtension()));
        std::string const outDir(files::getParentDir(file));
        MRDOCS_TRY(writeToFile(file, [&](std::ostream& os) -> Expected<void>
            { return renderSinglePage(os, corpus, config, reporter, params); }));
        MRDOCS_TRY(copyStylesheets(config, outDir, reporter));
        MRDOCS_TRY(writeTagfile(outDir));
        return {};
    }

    // Multi-page: one file per symbol inside the output directory.
    HandlebarsURLGenerator const urlGenerator(corpus, config, fileExtension());
    BuilderOptions const options = builderOptions(config, params, reporter);
    ThreadPool threadPool(config.concurrency);
    MRDOCS_TRY(
        ExecutorGroup<Builder> ex,
        createExecutors(
            *this, corpus, config, urlGenerator, options, threadPool));
    MultiPageVisitor visitor(ex, outputPath, corpus, config);
    visitor(corpus.globalNamespace());

    auto errors = ex.wait();
    MRDOCS_CHECK_OR(errors.empty(), Unexpected(errors));
    reporter.info("Generated {} pages", visitor.count());

    MRDOCS_TRY(copyStylesheets(config, outputPath, reporter));
    MRDOCS_TRY(writeTagfile(outputPath));
    return {};
}

Expected<void>
HandlebarsGenerator::
buildTagfile(
    std::ostream& os,
    Corpus const& corpus,
    Config const& config,
    report::Reporter& reporter) const
{
    dom::Object const params = getGeneratorParams(*this, config);
    MRDOCS_TRY(
        Config const own, withOwnMultipage(*this, config, params));
    return buildTagfile(os, corpus, own, reporter, params);
}

Expected<void>
HandlebarsGenerator::
buildTagfile(
    std::string_view const fileName,
    Corpus const& corpus,
    Config const& config,
    report::Reporter& reporter) const
{
    dom::Object const params = getGeneratorParams(*this, config);
    MRDOCS_TRY(
        Config const own, withOwnMultipage(*this, config, params));
    return buildTagfile(fileName, corpus, own, reporter, params);
}

Expected<void>
HandlebarsGenerator::
buildTagfile(
    std::ostream& os,
    Corpus const& corpus,
    Config const& config,
    report::Reporter& reporter,
    dom::Object const& generatorOptions) const
{
    HandlebarsURLGenerator const urlGenerator(corpus, config, fileExtension());
    RawOstream raw_os(os);
    if (config.multipage)
    {
        MRDOCS_TRY(auto tagFileWriter, TagfileWriter::create(
                        corpus,
                        config,
                        urlGenerator,
                        raw_os));
        tagFileWriter.build();
    }
    else
    {
        // The tagfile links to the page this generator writes
        auto const singlePagePath = getSinglePageFullPath(
            getGeneratorOutputPath(*this, config), fileExtension());
        MRDOCS_CHECK_OR(singlePagePath, Unexpected(singlePagePath.error()));
        auto const singlePathFilename = files::getFileName(*singlePagePath);
        MRDOCS_TRY(auto tagFileWriter, TagfileWriter::create(
                                corpus,
                                config,
                                urlGenerator,
                                raw_os,
                                singlePathFilename));
        tagFileWriter.build();
    }
    return {};
}

Expected<void>
HandlebarsGenerator::
buildTagfile(
    std::string_view const fileName,
    Corpus const& corpus,
    Config const& config,
    report::Reporter& reporter,
    dom::Object const& generatorOptions) const
{
    std::string const dir(files::getParentDir(fileName));
    MRDOCS_TRY(files::createDirectory(dir));
    std::ofstream os;
    try
    {
        os.open(std::string(fileName),
            std::ios_base::binary |
                std::ios_base::out |
                std::ios_base::trunc // | std::ios_base::noreplace
            );
    }
    catch(std::exception const& ex)
    {
        return Unexpected(formatError("std::ofstream threw \"{}\"", ex.what()));
    }
    MRDOCS_CHECK(os, formatError(
        "cannot open the tagfile \"{}\" for writing", fileName));
    try
    {
        return buildTagfile(os, corpus, config, reporter, generatorOptions);
    }
    catch(std::exception const& ex)
    {
        return Unexpected(formatError("buildTagfile threw \"{}\"", ex.what()));
    }
}

Expected<void>
HandlebarsGenerator::
renderSinglePage(
    std::ostream& os,
    Corpus const& corpus,
    Config const& config,
    report::Reporter& reporter,
    dom::Object const& params) const
{
    // Create corpus and executors
    HandlebarsURLGenerator const urlGenerator(corpus, config, fileExtension());
    BuilderOptions const options = builderOptions(config, params, reporter);
    ThreadPool threadPool(config.concurrency);
    MRDOCS_TRY(
        ExecutorGroup<Builder> ex,
        createExecutors(
            *this, corpus, config, urlGenerator, options, threadPool));

    // Embedded mode
    if (config.embedded)
    {
        // Visit the corpus
        SinglePageVisitor visitor(ex, corpus, config, os);
        visitor(corpus.globalNamespace());

        // Wait for all executors to finish and check errors
        auto errors = ex.wait();
        MRDOCS_CHECK_OR(errors.empty(), Unexpected(errors));

        return {};
    }

    // Wrapped mode
    Builder inlineBuilder(
        corpus, config, urlGenerator, options, createEscapeFn(*this));
    return inlineBuilder.renderWrapped(os, [&]() -> Expected<void> {
        // This helper will write contents directly to ostream
        SinglePageVisitor visitor(ex, corpus, config, os);
        visitor(corpus.globalNamespace());

        // Wait for all executors to finish and check errors
        auto errors = ex.wait();
        MRDOCS_CHECK_OR(errors.empty(), Unexpected(errors));

        return {};
    });
}

void
EscapeMap::
set(std::string_view source, std::string_view replacement)
{
    if (source.size() == 1)
    {
        set(source[0], replacement);
        return;
    }
    auto& bucket = multiByte_[static_cast<unsigned char>(source[0])];
    // Update in place when the same source is registered twice.
    for (auto& entry : bucket)
    {
        if (entry.first == source)
        {
            entry.second.assign(replacement);
            return;
        }
    }
    bucket.emplace_back(std::string(source), std::string(replacement));
}

void
EscapeMap::
apply(handlebars::OutputRef& out, std::string_view str) const
{
    std::size_t i = 0;
    while (i < str.size())
    {
        auto const byte = static_cast<unsigned char>(str[i]);
        // Multi-byte path: only entered when this byte has at least
        // one multi-byte rule registered. The longest match wins, so
        // a `**` rule takes precedence over a `*` rule at the same
        // position.
        auto const& bucket = multiByte_[byte];
        if (!bucket.empty())
        {
            std::string const* longestRepl = nullptr;
            std::size_t longestLen = 0;
            std::size_t const remaining = str.size() - i;
            for (auto const& [pattern, repl] : bucket)
            {
                if (pattern.size() <= remaining &&
                    pattern.size() > longestLen &&
                    str.compare(i, pattern.size(), pattern) == 0)
                {
                    longestRepl = &repl;
                    longestLen = pattern.size();
                }
            }
            if (longestRepl)
            {
                out << *longestRepl;
                i += longestLen;
                continue;
            }
        }
        // Single-byte fallback: array lookup, no allocation.
        std::string const& r = singleByte_[byte];
        if (r.empty())
        {
            out << str[i];
        }
        else
        {
            out << r;
        }
        ++i;
    }
}

void
HandlebarsGenerator::
escape(handlebars::OutputRef& out, std::string_view str) const
{
    escapeMap_.apply(out, str);
}

std::string
HandlebarsGenerator::
defaultStylesheetSource(Config const& config) const
{
    if (auto path = addon_paths::findFile(config, "html", "layouts", "style.css"))
        return *path;
    if (auto path = addon_paths::findFile(config, "common", "layouts", "style.css"))
        return *path;
    return {};
}

std::string
HandlebarsGenerator::
defaultStylesheetOutput(Config const& config) const
{
    return files::appendPath(config.stylesdir, defaultStylesheetName);
}

std::string
HandlebarsGenerator::
defaultHighlightStylesheetSource(Config const& config) const
{
    if (auto path = addon_paths::findFile(config, "common", "layouts", "highlight.css"))
        return *path;
    return {};
}

std::string
HandlebarsGenerator::
defaultHighlightStylesheetOutput(Config const& config) const
{
    return files::appendPath(config.stylesdir, defaultHighlightStylesheetName);
}

std::string
HandlebarsGenerator::
defaultHighlightScript() const
{
    return std::format(
        R"(// Load highlight.js from CDN and apply to all code blocks
(function() {{
    if (document.querySelector('script[data-mrdocs-hljs]'))
        return;
    var script = document.createElement('script');
    script.src = '{}';
    script.async = true;
    script.setAttribute('data-mrdocs-hljs', 'true');
    script.onload = function() {{
        var run = function() {{
            if (window.hljs)
                hljs.highlightAll();
        }};
        if (document.readyState === 'loading')
            document.addEventListener('DOMContentLoaded', run, {{ once: true }});
        else
            run();
    }};
    document.head.appendChild(script);
}})();)",
        highlightJsCdn);
}

/** Checks if a path is a remote URL.

    @param path The path or URL to check.
    @return True if the path starts with "http://" or "https://".
*/
static bool
isRemote(std::string_view path)
{
    return path.starts_with("http://") || path.starts_with("https://");
}

/*  Collect the stylesheets and scripts a rendered page references.

    This produces data only; copyStylesheets() writes any files. Each
    stylesheet is either linked (recorded so its file can be copied next to
    the output) or inlined (its contents read into inlineStyles for a
    <style> block), depending on the `linkcss` option.

    With no user `stylesheets` and default styles enabled, the built-in main
    and highlight stylesheets and the highlight.js loader script are added.
    Otherwise each `stylesheets` entry is used: a remote URL becomes an
    external link (link mode only); a local path is resolved against the
    config directory and linked or inlined.
*/
Expected<HandlebarsGenerator::StylesData>
HandlebarsGenerator::
prepareStylesheets(
    Config const& config,
    report::Reporter& reporter) const
{
    StylesData data;
    bool const linkMode = config.linkcss;

    auto addInlineFromFile = [&](std::string const& path) -> Expected<void>
    {
        MRDOCS_TRY(auto css, files::getFileText(path));
        data.inlineStyles.emplace_back(std::move(css));
        return {};
    };

    // Record a local stylesheet: linked (its file is copied to
    // `outputRelative` later) or inlined into the page.
    auto linkOrInline = [&](std::string const& sourcePath,
                            std::string const& outputRelative) -> Expected<void>
    {
        if (!linkMode)
        {
            return addInlineFromFile(sourcePath);
        }
        data.stylesheets.push_back(
            StylesheetRef{sourcePath, outputRelative, false});
        return {};
    };

    std::vector<std::string> const entries = config.stylesheets;
    if (entries.empty() && !config.noDefaultStyles)
    {
        data.hasDefaultStyles = true;
        auto const source = defaultStylesheetSource(config);
        auto const output = defaultStylesheetOutput(config);
        if (!source.empty() && !output.empty())
        {
            if (auto r = linkOrInline(source, output); !r)
            {
                reporter.warn("Failed to read default stylesheet: {}", r.error());
            }
        }
        auto const hlSource = defaultHighlightStylesheetSource(config);
        auto const hlOutput = defaultHighlightStylesheetOutput(config);
        if (!hlSource.empty() && !hlOutput.empty())
        {
            auto const rel = files::appendPath(config.stylesdir, hlOutput);
            if (auto r = linkOrInline(hlSource, rel); !r)
            {
                reporter.warn("Failed to read highlight stylesheet: {}", r.error());
            }
        }
        data.inlineScripts.push_back(defaultHighlightScript());
    }

    auto const baseDir = config.configDir();
    for (auto const& entry : entries)
    {
        if (entry.empty())
        {
            continue;
        }
        if (isRemote(entry))
        {
            MRDOCS_CHECK(linkMode, formatError(
                "Remote stylesheet \"{}\" requires linkcss=true", entry));
            data.stylesheets.push_back(StylesheetRef{"", entry, true});
            continue;
        }
        std::string sourcePath = files::makePosixStyle(
            files::isAbsolute(entry)
                ? entry
                : files::makeAbsolute(entry, baseDir));
        MRDOCS_CHECK(
            files::exists(sourcePath),
            formatError("Stylesheet path does not exist: {}", sourcePath));
        std::string const rel = files::isAbsolute(entry)
            ? std::string(files::getFileName(entry))
            : files::makePosixStyle(entry);
        MRDOCS_TRY(linkOrInline(
            sourcePath, files::appendPath(config.stylesdir, rel)));
    }

    for (auto& sheet : data.stylesheets)
    {
        if (!sheet.external)
        {
            sheet.outputRelative = files::makePosixStyle(sheet.outputRelative);
        }
    }
    return data;
}

Expected<void>
HandlebarsGenerator::
copyStylesheets(
    Config const& config,
    std::string_view outputDir,
    report::Reporter& reporter) const
{
    // Only linked-and-copied CSS lands on disk, and only when we have a
    // directory to copy it into (the stream/embedded paths do not).
    if (!config.linkcss || !config.copycss || outputDir.empty())
    {
        return {};
    }
    MRDOCS_TRY(StylesData const data, prepareStylesheets(config, reporter));
    for (auto const& sheet : data.stylesheets)
    {
        if (sheet.external)
        {
            continue;
        }
        auto const targetPath =
            files::appendPath(outputDir, sheet.outputRelative);
        MRDOCS_TRY(files::createDirectory(files::getParentDir(targetPath)));
        std::error_code ec;
        std::filesystem::copy_file(
            sheet.sourcePath,
            targetPath,
            std::filesystem::copy_options::overwrite_existing,
            ec);
        MRDOCS_CHECK(
            !ec,
            formatError(
                "Failed to copy stylesheet \"{}\" to \"{}\": {}",
                sheet.sourcePath,
                targetPath,
                ec.message()));
    }
    return {};
}

BuilderOptions
HandlebarsGenerator::
builderOptions(
    Config const& config,
    dom::Object params,
    report::Reporter& reporter) const
{
    BuilderOptions options;
    options.fileExtension = fileExtension();
    options.formatChain = formatChain();
    options.params = std::move(params);
    if (auto res = prepareStylesheets(config, reporter); res)
    {
        auto const& data = *res;
        options.stylesheets = [&]() {
            dom::Array arr;
            for (auto const& sheet : data.stylesheets)
            {
                dom::Object obj;
                obj.set("path", sheet.outputRelative);
                obj.set("external", sheet.external);
                arr.emplace_back(std::move(obj));
            }
            return arr;
        }();

        dom::Array inlineArr;
        for (auto const& css : data.inlineStyles)
            inlineArr.emplace_back(css);
        options.inlineStyles = inlineArr;

        dom::Array inlineScriptArr;
        for (auto const& script : data.inlineScripts)
            inlineScriptArr.emplace_back(script);
        options.inlineScripts = inlineScriptArr;
        options.hasDefaultStyles = data.hasDefaultStyles;
    }
    else
    {
        reporter.warn(
            "Failed to prepare stylesheets for corpus: {}",
            res.error());
    }
    return options;
}

} // mrdocs::hbs
