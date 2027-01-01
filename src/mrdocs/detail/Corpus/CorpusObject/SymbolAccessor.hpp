//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLACCESSOR_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLACCESSOR_HPP

#include "DynamicAccessor.hpp"
#include "SymbolEntries.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>
#include <format>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>

namespace mrdocs::detail {

/*  The accessor of a symbol of a corpus, which finds the symbol by its ID.

    A script keeps an object of `lib::f`. The object finds `lib::f` after
    other symbols are added, and finds nothing after `corpus.delete(f)`.

    C++ code can also have replaced the symbol since the last update of the
    entries, so the corpus has to agree with the entry.
*/
template <final_class_of<Symbol> S>
class SymbolAccessor
{
    Corpus* corpus_;
    std::shared_ptr<SymbolEntries::Entry> entry_;

public:
    SymbolAccessor(
        Corpus& corpus, std::shared_ptr<SymbolEntries::Entry> entry)
        : corpus_(&corpus)
        , entry_(std::move(entry))
    {
    }

    // Return the symbol, or null when the corpus does not hold it
    S const*
    read() const
    {
        MRDOCS_CHECK_OR(entry_->symbol, nullptr);
        Optional<S const&> const found = corpus_->get<S>(entry_->id);
        return found && std::addressof(*found) == entry_->symbol
            ? std::addressof(*found) : nullptr;
    }

    // Change the symbol with `Corpus::modify`, so the next lookup sees the change.
    // When the change gives the symbol an ID that is invalid or belongs to
    // another symbol, the symbol keeps the one it had and the function throws
    void
    write(std::function<void(S&)> const& change) const
    {
        if (!read())
        {
            throw std::runtime_error("the corpus does not hold the symbol");
        }
        SymbolID const id = entry_->id;
        SymbolID requested = id;
        bool const taken = !corpus_->modify<S>(id, [&](S& symbol)
        {
            change(symbol);
            requested = symbol.id;
            if (!requested)
            {
                symbol.id = id;
            }
        });
        if (!requested || taken)
        {
            throw std::runtime_error(std::format(
                "cannot change the id of the symbol {} to {}: {}",
                toBase58Str(id), toBase58Str(requested),
                id == SymbolID::global ? "the global namespace keeps its id" :
                taken ? "the corpus holds another symbol with that id"
                      : "it is not a symbol id"));
        }
        entry_->id = requested;
    }
};

static_assert(accessor_of<SymbolAccessor<RecordSymbol>, RecordSymbol>);

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLACCESSOR_HPP
