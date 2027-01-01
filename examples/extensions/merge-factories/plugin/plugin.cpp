//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

// The C++ version of the merge-factories transform on the Corpus Transforms
// page: one function `make_shape` documents all the `make_<shape>` functions
// and takes their place.

#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Extensions/TransformExtensionContext.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Plugin.hpp>
#include <mrdocs/Transform.hpp>
#include <utility>
#include <vector>

namespace {

// tag::merge[]
mrdocs::FunctionSymbol
mergeFactories(std::vector<mrdocs::FunctionSymbol> const& factories)
{
    mrdocs::FunctionSymbol shape(factories.front().id);
    shape.Name = "make_shape";
    shape.Anchor = "make_shape";
    shape.Parent = factories.front().Parent;
    shape.Extraction = mrdocs::ExtractionMode::Regular;
    shape.Loc = factories.front().Loc;
    shape.doc.emplace();
    shape.doc->brief = mrdocs::doc::BriefBlock("Make one of the shapes.");
    for (mrdocs::FunctionSymbol const& factory : factories)
    {
        mrdocs::doc::ParagraphBlock paragraph;
        paragraph.emplace_back<mrdocs::doc::TextInline>(
            factory.Name + ": " + mrdocs::doc::getAsPlainText(*factory.doc->brief));
        shape.doc->Document.emplace_back(std::move(paragraph));
    }
    return shape;
}
// end::merge[]

} // (anon)

MRDOCS_PLUGIN_MAIN(plugin)
{
// tag::transform[]
    return plugin.registerTransform("merge-factories",
        [](mrdocs::TransformExtensionContext const& ctx) -> mrdocs::Expected<void>
        {
            mrdocs::Corpus& corpus = *ctx.corpus;
            std::vector<mrdocs::FunctionSymbol> factories;
            for (mrdocs::SymbolID const& id : corpus.globalNamespace().Members.Functions)
            {
                auto const function = corpus.get<mrdocs::FunctionSymbol>(id);
                if (function && function->Name.starts_with("make_"))
                {
                    factories.push_back(*function);
                }
            }
            if (factories.empty()) { return {}; }

            for (mrdocs::FunctionSymbol const& factory : factories)
            {
                corpus.extract(factory.id);
            }
            corpus.insert(mergeFactories(factories));
            corpus.modify<mrdocs::NamespaceSymbol>(mrdocs::SymbolID::global,
                [&corpus](mrdocs::NamespaceSymbol& lib)
                {
                    std::erase_if(lib.Members.Functions,
                        [&corpus](mrdocs::SymbolID const& id)
                        {
                            return !corpus.exists(id);
                        });
                });
            return {};
        });
// end::transform[]
}
