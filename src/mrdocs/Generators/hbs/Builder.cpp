//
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

#include "Builder.hpp"
#include "AddonPaths.hpp"
#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol/ExtractionMode.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/DescribedToDom.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <algorithm>
#include <filesystem>
#include <format>
#include <ranges>
#include <vector>

namespace mrdocs {

namespace hbs {

namespace {

/** Register each `.hbs` file under a directory as a Handlebars partial.

    The partial is named by its relative path without the extension:
    `components/button.hbs` is `components/button`.

    @param hbs The Handlebars instance to register partials with.
    @param partialsPath The directory path to scan for partial files.
*/
void
loadPartials(
    handlebars::Handlebars& hbs,
    std::string const& partialsPath)
{
    if (!files::exists(partialsPath))
    {
        return;
    }
    auto exp = forEachFile(partialsPath, true,
        [&](std::string_view pathName) -> Expected<void>
        {
            // Skip directories
            MRDOCS_CHECK_OR(!files::isDirectory(pathName), {});

            // Get template relative path
            std::filesystem::path relPath = pathName;
            relPath = relPath.lexically_relative(partialsPath);

            // Skip non-handlebars files
            MRDOCS_CHECK_OR(relPath.extension() == ".hbs", {});

            // Remove any file extensions
            while(relPath.has_extension())
            {
                relPath.replace_extension();
            }

            // Load partial contents
            MRDOCS_TRY(std::string text, files::getFileText(pathName));

            // Register partial
            hbs.registerPartial(relPath.generic_string(), text);
            return {};
        });
    if (!exp)
    {
        exp.error().throwError();
    }
}

/** Make a URL relative to another URL, as Antora does.

    `/a/b.html` seen from `/a/c/d.html` is `../b.html`. The current page is
    the source when `from` is not given, and a fragment such as `#top`
    counts as the file at the root. A URL that starts with `//` stays as it
    is, and empty segments are dropped.

    @param to0 The target URL to make relative.
    @param from0 The source URL to relativize from (optional).
    @param options Handlebars options containing context data.
    @return The relative URL path, or the original URL if not absolute.

    @see https://gitlab.com/antora/antora-ui-default/-/blob/master/src/helpers/relativize.js
*/
dom::Value
relativize_fn(
    dom::Value to0,
    dom::Value from0,
    dom::Value options)
{
    if (!to0)
    {
        return "#";
    }

    if (!to0.isString())
    {
        return to0;
    }

    // A URL that starts with `//` names another host
    std::string_view to = to0.getString().get();
    if (!to.starts_with('/') || to.starts_with("//"))
    {
        return to0;
    }

    // Single argument invocation
    bool const singleArg = !options;
    if (singleArg)
    {
        // NOTE only legacy invocation provides both to and from0
        options = from0;
        from0 = options.lookup("data.root.page.url");
    }

    // If `from` is still not set as a string
    if (!from0.isString() || from0.getString().empty())
    {
        return to;
    }
    std::string_view const from = from0.getString().get();

    // Find anchor in URL
    std::string_view hash;
    std::size_t const hashIdx = to.find('#');
    if (hashIdx != std::string_view::npos)
    {
        hash = to.substr(hashIdx);
        to = to.substr(0, hashIdx);
    }

    // Handle the case where they are the same URL
    if (to == from)
    {
        if (!hash.empty())
        {
            return hash;
        }
        if (files::isDirsy(to))
        {
            return "./";
        }
        return files::getFileName(to);
    }

    // Handle the general case
    // A single-page output names the current page with a fragment, such as
    // `#top`, and that page is the one file of the output, at its root.
    std::string const fromDir = from.starts_with('#')
        ? std::string("/")
        : std::string(files::getParentDir(from));
    std::string relativePath = std::filesystem::path(to).lexically_relative(fromDir).generic_string();
    if (relativePath.empty())
    {
        relativePath = ".";
    }
    if (!relativePath.starts_with("../") && !relativePath.starts_with("./"))
    {
        // relative hrefs needs to explicitly include "./" so that
        // they are always treated as relative to the current page
        relativePath = "./" + relativePath;
    }
    relativePath += hash;
    return relativePath;
}

/** Register the partials of several directories; a later one overrides an earlier one.

    @param hbs The Handlebars instance to register partials with.
    @param dirs The list of directories to load partials from.
*/
void
registerPartials(handlebars::Handlebars& hbs, std::vector<std::string> const& dirs)
{
    for (auto const& dir : dirs)
        loadPartials(hbs, dir);
}

/** Register the helpers available in all templates.

    They are registered before the user's helpers, which can override them.

    @param hbs The Handlebars instance to register helpers with.
*/
void
registerDefaultHelpers(
    handlebars::Handlebars& hbs)
{
    hbs.registerHelper("primary_location",
        dom::makeInvocable([](dom::Value const& v) -> dom::Value
        {
            dom::Value const sourceInfo = v.get("loc");
            if (!sourceInfo)
                return nullptr;

            dom::Value decls = sourceInfo.get("loc");
            if (dom::Value def = sourceInfo.get("defLoc"))
            {
                if (dom::Value const kind = v.get("kind");
                    kind == "record" || kind == "enum")
                    return def;
                if (!decls ||
                    !decls.isArray() ||
                    decls.getArray().empty())
                    return def;
            }
            if (!decls.isArray() || decls.getArray().empty())
                return nullptr;

            for (dom::Value const& loc : decls.getArray())
            {
                if (loc.get("documented"))
                    return loc;
            }
            return decls.getArray().get(0);
        }));

    handlebars::helpers::registerConstructorHelpers(hbs);
    handlebars::helpers::registerStringHelpers(hbs);
    handlebars::helpers::registerAntoraHelpers(hbs);
    handlebars::helpers::registerLogicalHelpers(hbs);
    handlebars::helpers::registerMathHelpers(hbs);
    handlebars::helpers::registerContainerHelpers(hbs);
    handlebars::helpers::registerTypeHelpers(hbs);
    hbs.registerHelper("relativize", dom::makeInvocable(
        [](dom::Value targetUrl, dom::Value sourceUrl, dom::Value options)
        {
            return relativize_fn(
                std::move(targetUrl), std::move(sourceUrl), std::move(options));
        }));
}

/** Collect the helper files of some directories by extension, recursively.

    A file with a name that starts with `_` is a utility script, loaded
    before the helpers; the others are helpers named by their stem.

    @param helperDirs The directories to scan for helper files.
    @param ext The file extension to match (e.g. `.js`, `.lua`).
    @param[out] utilityFiles Paths of utility scripts to run before helpers.
    @param[out] helperFiles (helper name, path) pairs, in directory order.
    @return Success, or the underlying filesystem error.
*/
Expected<void>
collectHelperFiles(
    std::vector<std::string> const& helperDirs,
    std::string_view ext,
    std::vector<std::string>& utilityFiles,
    std::vector<std::pair<std::string, std::string>>& helperFiles)
{
    for (auto const& dir : helperDirs)
    {
        if (!files::exists(dir))
            continue;

        auto exp = forEachFile(dir, true,
            [&](std::string_view pathName) -> Expected<void>
            {
                if (!pathName.ends_with(ext))
                    return {};
                auto name = files::getFileName(pathName);
                name.remove_suffix(ext.size());

                if (name.starts_with("_"))
                    utilityFiles.emplace_back(pathName);
                else
                    helperFiles.emplace_back(std::string(name), std::string(pathName));
                return {};
            });
        if (!exp)
            return Unexpected(exp.error());
    }
    return {};
}

/** Register the JavaScript helpers of the addon directories.

    Each `.js` file is a helper named by its stem. A file that starts with
    `_` is a utility script, run first in alphabetical order to define what
    the helpers share.

    @param hbs The Handlebars instance to register helpers with.
    @param ctx The JavaScript context for script execution.
    @param helperDirs The directories to scan for helper files.
    @return Success, or an error if loading/registration fails.
*/
Expected<void>
registerUserJsHelpers(
    handlebars::Handlebars& hbs,
    js::Context& ctx,
    std::vector<std::string> const& helperDirs)
{
    // Utility files run first, in alphabetical order, so `_a.js` can define
    // what `_b.js` and the helpers use.
    std::vector<std::string> utilityFiles;
    std::vector<std::pair<std::string, std::string>> helperFiles; // (name, path)

    MRDOCS_TRY(collectHelperFiles(helperDirs, ".js", utilityFiles, helperFiles));

    std::sort(utilityFiles.begin(), utilityFiles.end());

    // Load utilities first (they define globals available to helpers).
    // Each utility is loaded in its own scope; globals persist across scopes.
    for (auto const& utilPath : utilityFiles)
    {
        js::Scope scope(ctx);
        MRDOCS_TRY(auto script, files::getFileText(utilPath));
        auto exp = scope.script(script);
        if (!exp)
        {
            return Unexpected(formatError(
                "Error loading utility {}: {}",
                utilPath, exp.error().message()));
        }
    }

    // Load helpers (they can use globals defined by utilities).
    // Each helper is registered in its own scope via js::registerHelper.
    for (auto const& [name, path] : helperFiles)
    {
        MRDOCS_TRY(auto script, files::getFileText(path));
        MRDOCS_TRY(js::registerHelper(hbs, name, ctx, script));
    }

    return {};
}

/** Register the Lua helpers of the addon directories.

    As @ref registerUserJsHelpers, for `.lua` files. A `.lua` helper
    replaces a `.js` helper of the same name.

    @param hbs The Handlebars instance to register helpers with.
    @param ctx The Lua context for script execution.
    @param helperDirs The directories to scan for helper files.
    @return Success, or an error if loading/registration fails.
*/
Expected<void>
registerUserLuaHelpers(
    handlebars::Handlebars& hbs,
    lua::Context& ctx,
    std::vector<std::string> const& helperDirs)
{
    std::vector<std::string> utilityFiles;
    std::vector<std::pair<std::string, std::string>> helperFiles; // (name, path)

    MRDOCS_TRY(collectHelperFiles(helperDirs, ".lua", utilityFiles, helperFiles));

    std::sort(utilityFiles.begin(), utilityFiles.end());

    for (auto const& utilPath : utilityFiles)
    {
        lua::Scope scope(ctx);
        MRDOCS_TRY(auto script, files::getFileText(utilPath));
        MRDOCS_TRY(auto chunk, scope.loadChunk(script, utilPath));
        auto exp = chunk.call();
        if (!exp)
        {
            return Unexpected(formatError(
                "Error loading utility {}: {}",
                utilPath, exp.error().message()));
        }
    }

    for (auto const& [name, path] : helperFiles)
    {
        MRDOCS_TRY(auto script, files::getFileText(path));
        MRDOCS_TRY(lua::registerHelper(hbs, name, ctx, script));
    }

    return {};
}

/** Load a layout template; a later directory overrides an earlier one.

    @param templates The map to store loaded templates (filename -> content).
    @param layoutDirs The directories to search for the template.
    @param filename The template filename to load (e.g., "index.html.hbs").
    @return Success, or an error if the template is not found.
*/
Expected<void, Error>
loadLayoutTemplate(
    std::map<std::string, std::string, std::less<>>& templates,
    std::vector<std::string> const& layoutDirs,
    std::string const& filename)
{
    bool loaded = false;
    for (auto const& dir : layoutDirs)
    {
        auto const pathName = files::appendPath(dir, filename);
        if (!files::exists(pathName))
            continue;
        MRDOCS_TRY(auto text, files::getFileText(pathName));
        templates[filename] = std::move(text); // later dirs override
        loaded = true;
    }
    if (!loaded)
    {
        return Unexpected(formatError(
            "Template {} not found in addons search path", filename));
    }
    return {};
}

} // (anon)

Builder::
Builder(
    Corpus const& corpus,
    Config const& config,
    HandlebarsURLGenerator const& urlGenerator,
    BuilderOptions const& options,
    std::function<void(handlebars::OutputRef&, std::string_view)> escapeFn)
    : escapeFn_(std::move(escapeFn))
    , corpus_(corpus)
    , config_(config)
    , urlGenerator_(urlGenerator)
    , options_(options)
{
    auto const roots = addon_paths::addonRoots(config_);
    // The format-inheritance chain: this generator's format id plus the
    // ids it extends, most-general first (e.g. {"adoc", "md"} for a `md`
    // generator that extends `adoc`). Partials and helpers are searched
    // along it so a derived format inherits its base's addons.
    auto const& formatChain = options_.formatChain;
    auto const partialDirs = addon_paths::partialDirs(roots, formatChain);
    auto const helperDirs = addon_paths::helperDirs(roots, formatChain);
    // Layouts do not inherit: each format owns its index.<id>.hbs and
    // wrapper.<id>.hbs because the filename is keyed on the leaf id.
    auto const layoutDirs = addon_paths::layoutDirs(roots, options_.fileExtension);

    // Load partials (later dirs overwrite earlier ones because we walk in order)
    registerPartials(hbs_, partialDirs);

    // Built-in helpers first, then user scripts (JS and Lua) so user code
    // can override built-ins. JS runs before Lua, so a Lua helper with the
    // same name as a JS helper takes precedence (last-write-wins on the
    // Handlebars side).
    registerDefaultHelpers(hbs_);

    // The shared `mrdocs` root object, built once. The generator adds to the
    // object of the corpus what only it knows: the URLs of the pages.
    dom::Value corpusVal = dom::valueFrom(corpus_);
    // `getUrl` takes the name as the page has it, and the symbol it is written
    // in. A name with a symbol links to it. A name with only a `literal` is
    // looked up in that scope and the tagfiles.
    corpusVal.getObject().set("getUrl", dom::makeInvocable(
        [this](dom::Value const& nameObject,
            dom::Value const& scopeObject) -> dom::Value
        {
            if (!nameObject.isObject())
            {
                return nullptr;
            }
            Corpus const& held = corpus_;
            dom::Value const idV = nameObject.get("id");
            std::optional<SymbolID> const id = idV.isString()
                ? fromBase58Str(idV.getString()) : std::nullopt;
            Optional<Symbol const&> const sym = id ? held.get(*id) : std::nullopt;
            if (!sym)
            {
                // A reference that names no symbol of the corpus, such as
                // the exception of a `@throws`, may name one a tagfile lists
                dom::Value const literal = nameObject.get("literal");
                if (!literal.isString())
                {
                    return nullptr;
                }
                SymbolID scope = SymbolID::global;
                if (scopeObject.isObject() && scopeObject.get("id").isString())
                {
                    if (std::optional<SymbolID> const contextID =
                            fromBase58Str(scopeObject.get("id").getString()))
                    {
                        scope = *contextID;
                    }
                }
                return urlGenerator_.getReferenceURL(literal.getString(), scope)
                    .value_or(std::string());
            }
            return urlGenerator_.getURL(*sym).value_or(std::string());
        }));
    // The id of the heading of a symbol, qualified so that it is unique on a
    // page. It is a helper because an id is an attribute value, which a
    // partial cannot produce.
    corpusVal.getObject().set("qualifiedAnchor", dom::makeInvocable(
        [this](dom::Value const& symV) -> dom::Value
        {
            if (!symV.isObject())
            {
                return nullptr;
            }
            dom::Value const idV = symV.get("id");
            if (!idV.isString())
            {
                return nullptr;
            }
            std::optional<SymbolID> const id =
                fromBase58Str(idV.getString());
            if (!id)
            {
                return nullptr;
            }
            Optional<Symbol const&> sym = corpus_.get(*id);
            if (!sym)
            {
                return nullptr;
            }
            return dom::Value(urlGenerator_.getQualifiedAnchor(*sym, '-'));
        }));
    // `isImplementationDefined` tells a template whether one of its values
    // names an implementation-defined symbol, so lists can drop such entries
    // with the generic `reject` helper instead of a dedicated filter. It
    // accepts a symbol id string, an object with a top-level `id` (a friend),
    // or a base object whose `type.name.id` names the symbol. Anything it
    // cannot resolve is treated as not implementation-defined, so `reject`
    // fails open and keeps it.
    corpusVal.getObject().set("isImplementationDefined", dom::makeInvocable(
        [&](dom::Value const& v) -> dom::Value
        {
            std::optional<SymbolID> id;
            if (v.isString())
            {
                id = fromBase58Str(v.getString());
            }
            else if (v.isObject())
            {
                dom::Value const idV =
                    v.get("id").isString() ? v.get("id") : v.lookup("type.name.id");
                if (idV.isString())
                {
                    id = fromBase58Str(idV.getString());
                }
            }
            if (!id)
            {
                return false;
            }
            Optional<Symbol const&> sym = corpus_.get(*id);
            return sym &&
                sym->Extraction == ExtractionMode::ImplementationDefined;
        }));
    dom::Object mrdocsObj;
    mrdocsObj.set("corpus", corpusVal);
    mrdocs_ = dom::Value(std::move(mrdocsObj));

    if (auto exp = registerUserJsHelpers(hbs_, ctx_, helperDirs); !exp)
        exp.error().throwError();
    if (auto exp = registerUserLuaHelpers(hbs_, lua_ctx_, helperDirs); !exp)
        exp.error().throwError();

    // Load layout templates
    if (auto exp = loadLayoutTemplate(templates_, layoutDirs, std::format("index.{}.hbs", options_.fileExtension)); !exp)
        exp.error().throwError();
    if (auto exp = loadLayoutTemplate(templates_, layoutDirs, std::format("wrapper.{}.hbs", options_.fileExtension)); !exp)
        exp.error().throwError();
}

//------------------------------------------------

Expected<void>
Builder::
callTemplate(
    std::ostream& os,
    std::string_view name,
    dom::Value const& context)
{
    auto it = templates_.find(name);
    MRDOCS_CHECK(it != templates_.end(), formatError("Template {} not found", name));
    std::string_view fileText = it->second;
    handlebars::HandlebarsOptions options;
    options.escapeFunction = escapeFn_;
    handlebars::OutputRef out(os);
    Expected<void, handlebars::Error> exp =
        hbs_.tryRenderTo(out, fileText, context, options);
    if (!exp)
    {
        return Unexpected(Error(exp.error().what()));
    }
    return {};
}

//------------------------------------------------
static std::string
makeRelfileprefix(std::string_view url)
{
    if (!url.starts_with('/'))
        return {};

    std::size_t const depth = static_cast<std::size_t>(
        std::ranges::count(url.substr(1), '/'));

    std::string prefix;
    prefix.reserve(depth * 3);
    for (std::size_t i = 0; i < depth; ++i)
        prefix.append("../");
    return prefix;
}

dom::Object
Builder::
createContext(Symbol const& I)
{
    dom::Object ctx;
    dom::Object page;
    page.set("stylesheets", options_.stylesheets);
    page.set("inlineStyles", options_.inlineStyles);
    page.set("inlineScripts", options_.inlineScripts);
    page.set("hasDefaultStyles", options_.hasDefaultStyles);
    std::string const url = urlGenerator_.getURL(I).value_or(std::string());
    if (config_.multipage)
    {
        page.set("relfileprefix", makeRelfileprefix(url));
    }
    // The URL of the page currently being rendered. `relativize` reads it
    // from `data.root.page.url` to make hrefs relative to this page.
    page.set("url", url);
    ctx.set("page", page);
    ctx.set("symbol", dom::valueFrom(I));
    ctx.set("mrdocs", mrdocs_);
    ctx.set("config", describedToDom(config_));
    // The active generator's id, so templates can index per-generator
    // settings, e.g. lookup config.generator-options.<generatorId>.
    ctx.set("generatorId", options_.fileExtension);
    ctx.set("generatorConfig", dom::Value(options_.params));

    return ctx;
}

template <std::derived_from<Symbol> T>
Expected<void>
Builder::
operator()(std::ostream& os, T const& I)
{
  std::string const templateFile = indexTemplateFile();
  dom::Object const ctx = createContext(I);

    if (config_.embedded || !config_.multipage) {
    // Single page or embedded pages render the index template directly
    // without the wrapper
    return callTemplate(os, templateFile, ctx);
  }

    // Multipage output: render the wrapper template
    // The context receives the original symbol and the contents from rendering
    // the index template
    auto const wrapperFile = wrapperTemplateFile();
    dom::Object const wrapperCtx = handlebars::createFrame(ctx);
    wrapperCtx.set("contents", dom::makeInvocable([this, templateFile, ctx, &os](
        dom::Value const&) -> dom::Expected<dom::Value>
        {
            // Helper to write contents directly to stream
            // Reuse the already-built context to avoid recomputing DOM data.
            if (auto exp = callTemplate(os, templateFile, ctx); !exp)
            {
                return Unexpected(dom::Error(std::string(exp.error().message())));
            }
            return {};
        }));
    return callTemplate(os, wrapperFile, wrapperCtx);
}

// Compile the Builder::operator() for each Symbol type
#define INFO(T) template Expected<void> Builder::operator()<T##Symbol>(std::ostream&, T##Symbol const&);
#include <mrdocs/Metadata/Symbol/SymbolNodes.inc>

Expected<void>
Builder::
renderWrapped(
    std::ostream& os,
    std::function<Expected<void>()> contentsCb)
{
    auto const wrapperFile =
        wrapperTemplateFile();
    dom::Object ctx;
    dom::Object page;
    page.set("stylesheets", options_.stylesheets);
    page.set("inlineStyles", options_.inlineStyles);
    page.set("inlineScripts", options_.inlineScripts);
    page.set("hasDefaultStyles", options_.hasDefaultStyles);
    ctx.set("page", page);
    ctx.set("mrdocs", mrdocs_);
    ctx.set("config", describedToDom(config_));
    // The active generator's id, so templates can index per-generator
    // settings, e.g. lookup config.generator-options.<generatorId>.
    ctx.set("generatorId", options_.fileExtension);
    ctx.set("generatorConfig", dom::Value(options_.params));
    ctx.set("contents",
            dom::makeInvocable([&](dom::Value const &) -> dom::Expected<dom::Value> {
              if (auto exp = contentsCb(); !exp) {
                return Unexpected(dom::Error(std::string(exp.error().message())));
              }
              return {};
            }));

    return callTemplate(os, wrapperFile, ctx);
}

std::string
Builder::
indexTemplateFile() const
{
    return std::format("index.{}.hbs", options_.fileExtension);
}

std::string
Builder::
wrapperTemplateFile() const
{
    return std::format("wrapper.{}.hbs", options_.fileExtension);
}


} // hbs
} // mrdocs
