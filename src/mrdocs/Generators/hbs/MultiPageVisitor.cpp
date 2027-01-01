//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "MultiPageVisitor.hpp"
#include "VisitorHelpers.hpp"
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <fstream>

namespace mrdocs::hbs {

template <std::derived_from<Symbol> T>
void
MultiPageVisitor::
operator()(T const& I)
{
    ex_.async([this, &I](Builder& builder)
    {
        if (shouldGenerate(I, config_))
        {
            // ===================================
            // Open the output file
            // ===================================
            std::string const path = files::appendPath(
                outputPath_, *builder.urlGenerator().getURL(I));
            std::string_view const dir(files::getParentDir(path));
            if (auto exp = files::createDirectory(dir); !exp)
            {
                exp.error().throwError();
            }
            std::ofstream os;
            try
            {
                os.open(path,
                        std::ios_base::binary |
                            std::ios_base::out |
                            std::ios_base::trunc // | std::ios_base::noreplace
                );
                if (!os.is_open()) {
                    formatError(R"(std::ofstream("{}") failed)", path)
                        .throwError();
                }
            }
            catch (std::exception const& ex)
            {
                formatError(R"(std::ofstream("{}") threw "{}")", path, ex.what())
                    .throwError();
            }

            // ===================================
            // Generate the output
            // ===================================
            if (auto exp = builder(os, I); !exp)
            {
                exp.error().throwError();
            }

            count_.fetch_add(1, std::memory_order_relaxed);
        }

        // ===================================
        // Visit the symbol members
        // ===================================
        MRDOCS_CHECK_OR(!I.isUsing());
        // A member is documented by the scope that holds it: a member a
        // record inherits, and a member of an inline namespace that the
        // setting lists in the scope around it as well, keep the scope that
        // holds them as their parent, so they are written once, from there.
        if constexpr (SymbolParent<T>)
        {
            constexpr Corpus::VisitMembersOptions opts = {
                .skipInherited = std::same_as<T, RecordSymbol> ||
                    std::same_as<T, NamespaceSymbol>};
            corpus_.visitMembers<opts>(I, *this);
        }
    });
}

#define INFO(T) template void MultiPageVisitor::operator()<T##Symbol>(T##Symbol const&);
#include <mrdocs/Metadata/Symbol/SymbolNodes.inc>

} // mrdocs::hbs
