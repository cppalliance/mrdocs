//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "SymbolEntries.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <memory>
#include <unordered_map>

namespace mrdocs::detail {

std::shared_ptr<SymbolEntries::Entry>
SymbolEntries::
get(Symbol const& symbol)
{
    std::shared_ptr<Entry>& entry = entries_[std::addressof(symbol)];
    if (!entry)
    {
        entry = std::make_shared<Entry>(std::addressof(symbol), symbol.id);
    }
    return entry;
}

void
SymbolEntries::
erase(Symbol const& symbol)
{
    auto const it = entries_.find(std::addressof(symbol));
    if (it != entries_.end())
    {
        it->second->symbol = nullptr;
        entries_.erase(it);
    }
}

void
SymbolEntries::
update(Corpus const& corpus)
{
    std::erase_if(entries_, [&](auto const& each)
    {
        Entry& entry = *each.second;
        Optional<Symbol const&> const found = corpus.get(entry.id);
        if (!found || std::addressof(*found) != entry.symbol)
        {
            entry.symbol = nullptr;
            return true;
        }
        return each.second.use_count() == 1;
    });
}

void
SymbolEntries::
clear()
{
    entries_.clear();
}

} // mrdocs::detail
