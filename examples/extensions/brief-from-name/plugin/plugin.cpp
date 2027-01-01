//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

// The C++ version of the brief-from-name transform on the Corpus Transforms
// page: a function named `is_<name>` gets the brief "Returns true if <name>."
// and a description for its single parameter.

#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Extensions/TransformExtensionContext.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Plugin.hpp>
#include <mrdocs/Transform.hpp>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace {

// tag::fill-brief[]
void
fillBrief(mrdocs::Symbol& symbol, std::string const& subject)
{
    if (!symbol.doc)
    {
        symbol.doc.emplace();
    }
    if (!symbol.doc->brief)
    {
        symbol.doc->brief = mrdocs::doc::BriefBlock(
            "Returns true if " + subject + ".");
    }
}
// end::fill-brief[]

// tag::fill-param[]
void
fillParam(mrdocs::Symbol& symbol, mrdocs::FunctionSymbol const& function,
    std::string const& subject)
{
    auto const& name = function.Params[0].Name;
    symbol.doc->params.emplace_back(name ? *name : std::string(),
        "The input examined for the " + subject + " property.");
}
// end::fill-param[]

// tag::describe[]
void
describePredicate(mrdocs::Corpus& corpus, mrdocs::SymbolID const& id)
{
    corpus.modify<mrdocs::FunctionSymbol>(id,
        [](mrdocs::FunctionSymbol& function)
        {
            if (!function.Name.starts_with("is_"))
            {
                return;
            }
            std::string subject = function.Name.substr(3);
            std::ranges::replace(subject, '_', ' ');
            fillBrief(function, subject);
            if (function.Params.size() == 1 && function.doc->params.empty())
            {
                fillParam(function, function, subject);
            }
        });
}
// end::describe[]

} // (anon)

MRDOCS_PLUGIN_MAIN(plugin)
{
// tag::transform[]
    return plugin.registerTransform("brief-from-name",
        [](mrdocs::TransformExtensionContext const& ctx) -> mrdocs::Expected<void>
        {
            // A change takes the symbol out of the corpus and puts it
            // back, so the walk collects the ids first
            std::vector<mrdocs::SymbolID> ids;
            for (mrdocs::Symbol const& symbol : *ctx.corpus)
            {
                ids.push_back(symbol.id);
            }
            for (mrdocs::SymbolID const& id : ids)
            {
                describePredicate(*ctx.corpus, id);
            }
            return {};
        });
// end::transform[]
}
