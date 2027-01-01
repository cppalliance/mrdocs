//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_AST_FRONTENDACTIONFACTORY_HPP
#define MRDOCS_LIB_AST_FRONTENDACTIONFACTORY_HPP

#include <mrdocs/Support/ExecutionContext.hpp>
#include "MissingSymbolSink.hpp"
#include <mrdocs/Config.hpp>
#include <clang/Tooling/Tooling.h>


namespace mrdocs {

class ASTActionFactory :
    public clang::tooling::FrontendActionFactory
{
    ExecutionContext& ex_;
    Config const& config_;
    MissingSymbolSink& missingSink_;
public:
    ASTActionFactory(
        ExecutionContext& ex,
        Config const& config,
        MissingSymbolSink& missingSink) noexcept
        : ex_(ex)
        , config_(config)
        , missingSink_(missingSink)
    {
    }

    std::unique_ptr<clang::FrontendAction>
    create() override;
};

/** Check whether a file path passes the location filters of `config`.

    A path passes when it is inside an `input` directory, is under no
    `exclude` entry, matches no `exclude-patterns`, and matches one of
    `file-patterns` when there are any. With `exclude = {"src/detail"}`,
    `src/a.hpp` passes and `src/detail/b.hpp` does not. Inclusion also
    resolves symbolic links, while exclusion matches the path as written.

    A pattern with several `*` groups can take exponential time.
*/
bool
passesFileFilters(Config const& config, std::string_view symbolPath);

} // mrdocs


#endif // MRDOCS_LIB_AST_FRONTENDACTIONFACTORY_HPP
