//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_GENERATORS_HBS_SINGLEPAGEVISITOR_HPP
#define MRDOCS_LIB_GENERATORS_HBS_SINGLEPAGEVISITOR_HPP

#include "Builder.hpp"
#include <mrdocs/Support/Concurrency/ExecutorGroup.hpp>
#include <mutex>
#include <ostream>
#include <string>
#include <vector>

namespace mrdocs::hbs {

/** Visitor which writes everything to a single page.
*/
class SinglePageVisitor
{
    ExecutorGroup<Builder>& ex_;
    Corpus const& corpus_;
    Config const& config_;
    std::ostream& os_;
    std::size_t numSymbols_ = 0;
    std::mutex mutex_;
    std::size_t topSymbol_ = 0;
    std::vector<Optional<std::string>> symbols_;

public:
    SinglePageVisitor(
        ExecutorGroup<Builder>& ex,
        Corpus const& corpus,
        Config const& config,
        std::ostream& os) noexcept
        : ex_(ex)
        , corpus_(corpus)
        , config_(config)
        , os_(os)
    {
    }

    /** Push a task for the specified Info to the executor group.

        If the Info object refers to other Info objects, their
        respective tasks are also pushed to the executor group.

    */
    template <std::derived_from<Symbol> T>
    void operator()(T const& I);

    /** Write a literal string at the next position in the page.

        The text is enqueued behind whatever symbols are already
        in flight, so the order of `operator()` calls and
        `writeText` calls is preserved in the output.
    */
    void writeText(std::string text);

private:
    void writePage(std::string pageText, std::size_t symbolIdx);
};

} // mrdocs::hbs

#endif
