//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_GENERATORS_HBS_BUILDER_HPP
#define MRDOCS_LIB_GENERATORS_HBS_BUILDER_HPP

#include "HandlebarsURLGenerator.hpp"
#include <mrdocs/Engines/JavaScript.hpp>
#include <mrdocs/Engines/Lua.hpp>
#include <mrdocs/Handlebars.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <map>
#include <ostream>
#include <string>
#include <vector>


namespace mrdocs {
namespace hbs {

/** What a Builder needs to render pages, besides the corpus and the URLs.
*/
struct BuilderOptions
{
    /** The extension of the pages, which also names the layouts.

        With "html", the layouts are `index.html.hbs` and `wrapper.html.hbs`.
    */
    std::string fileExtension;

    /** The formats that the partials and helpers come from.

        They are the ids of the formats the generator inherits from, most
        general first, and then its own id: `{"adoc", "md"}` for an `md`
        generator that extends `adoc`.
    */
    std::vector<std::string> formatChain;

    /** The `generator-options.<id>` block of the generator.

        Templates read it as `generatorConfig`.
    */
    dom::Object params;

    /** The stylesheets the page links to.

        Each is an object with `path`, a URL or a path in the output, and
        `external`, which is true for a URL.
    */
    dom::Array stylesheets;

    /** The text of each stylesheet that goes inside the page.
    */
    dom::Array inlineStyles;

    /** The text of each script that goes in the head of the page.
    */
    dom::Array inlineScripts;

    /** Whether the page has the default styles of MrDocs.
    */
    bool hasDefaultStyles = false;
};

/** Per-thread renderer for Handlebars output.

    A `HandlebarsGenerator` spins up one `Builder` per worker thread to
    keep template state, JS contexts, and caches isolated while the DOM
    visitors walk symbols in parallel. The generator itself orchestrates
    traversal and output paths, while `Builder` focuses solely on taking a
    single symbol (or a custom contents callback) and rendering the
    appropriate Handlebars templates.

    Separating the renderer from the generator avoids cross-thread
    contention on Handlebars state and keeps rendering concerns out of the
    generator’s coordination logic.
*/
class Builder
{
    js::Context ctx_;
    lua::Context lua_ctx_;
    handlebars::Handlebars hbs_;
    std::map<std::string, std::string, std::less<>> templates_;
    std::function<void(handlebars::OutputRef&, std::string_view)> escapeFn_;

    // The `mrdocs` root object shared by every rendered page, exposed to
    // templates as `@root.mrdocs`. Its `corpus` member is the object of the
    // corpus with the `getUrl` function of the generator.
    dom::Value mrdocs_;

    // The corpus the pages document
    Corpus const& corpus_;

    // The configuration of the generator, which templates read as `config`
    Config const& config_;

    // The URLs of the pages
    HandlebarsURLGenerator const& urlGenerator_;

    // The other inputs of the templates, shared by the builders of all threads
    BuilderOptions const& options_;

public:
    /** Constructor.

        Every reference must outlive the builder.

        @param corpus The corpus the pages document.
        @param config The configuration of the generator.
        @param urlGenerator The URLs of the pages.
        @param options The other inputs of the templates.
        @param escapeFn The function that escapes text for the output format.
    */
    Builder(
        Corpus const& corpus,
        Config const& config,
        HandlebarsURLGenerator const& urlGenerator,
        BuilderOptions const& options,
        std::function<void(handlebars::OutputRef&, std::string_view)> escapeFn);

    /** Return the URLs of the pages.
    */
    HandlebarsURLGenerator const&
    urlGenerator() const noexcept
    {
        return urlGenerator_;
    }

    /** Render the contents for a symbol.

        If the output is single page or embedded,
        this function renders the index template
        with the symbol.

        If the output is multi-page and not embedded,
        this function renders the wrapper template
        with the index template as the contents.

        @param os Stream to receive rendered output.
        @param I  Metadata symbol to render.
        @return Success or an error describing template or I/O failures.

        @par Example
        @code
        Builder b(corpus, config, urls, options, handlebars::escapeHTML);
        std::ostringstream out;
        b(out, *corpus.root()); // writes HTML/Adoc for the root symbol
        @endcode
    */
    template<std::derived_from<Symbol> T>
    Expected<void>
    operator()(std::ostream& os, T const&);

    /** Render the contents in the wrapper layout.

        This function will render the contents
        of the wrapper template.

        When the {{contents}} are rendered in the
        wrapper template, the specified function
        will be executed to render the contents
        of the page.

        @param os         Stream to receive rendered output.
        @param contentsCb Callback invoked to write the inner page
                           contents inside the wrapper layout.
        @return Success or an error from template rendering or the
                callback.

        @par Example
        @code
        b.renderWrapped(out, [&] {
            return b.callTemplate(out, "index.html.hbs", ctx);
        });
        @endcode

    */
    Expected<void>
    renderWrapped(
        std::ostream& os,
        std::function<Expected<void>()> contentsCb);

private:
    /** Path to the index template file resolved for the active generator. */
    std::string
    indexTemplateFile() const;

    /** Path to the wrapper (layout) template file when multi-page output is used. */
    std::string
    wrapperTemplateFile() const;

    /** Create a handlebars context with the symbol and helper information.

        The helper information includes all information from the
        config file, plus the symbol information.

        It also includes a sectionref helper that describes
        the section where the symbol is located.

        @param I Symbol to expose to the template.
        @return A DOM object with `page`, `symbol`, and `config` nodes
                ready for Handlebars rendering.
    */
    dom::Object
    createContext(Symbol const& I);

    /** Render a Handlebars template from the templates directory.

        @param os      Output stream to receive rendered bytes.
        @param name    Template filename (as registered in `templates_`).
        @param context DOM data passed into Handlebars.
        @return Success or an error describing template failures.
    */
    Expected<void>
    callTemplate(
        std::ostream& os,
        std::string_view name,
        dom::Value const& context);

};

} // hbs
} // mrdocs


#endif // MRDOCS_LIB_GENERATORS_HBS_BUILDER_HPP
