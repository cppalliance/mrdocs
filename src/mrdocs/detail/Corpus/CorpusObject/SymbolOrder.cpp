//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "SymbolOrder.hpp"
#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

namespace mrdocs::detail {

SymbolOrder::
SymbolOrder(Corpus const& corpus)
{
    update(corpus);
}

void
SymbolOrder::
update(Corpus const& corpus)
{
    symbols_.clear();
    symbols_.reserve(corpus.size());
    for (Symbol const& symbol : corpus)
    {
        symbols_.push_back(std::addressof(symbol));
    }
    deleted_.clear();
}

void
SymbolOrder::
append(Symbol const& symbol)
{
    symbols_.push_back(std::addressof(symbol));
}

void
SymbolOrder::
erase(Polymorphic<Symbol>&& symbol)
{
    Symbol const* const address = std::addressof(*symbol);
    deleted_.emplace(address, std::move(symbol));
}

void
SymbolOrder::
clear()
{
    std::ranges::fill(symbols_, nullptr);
    deleted_.clear();
}

Optional<Symbol const&>
SymbolOrder::
next(Cursor& cursor) const
{
    while (cursor < symbols_.size())
    {
        Symbol const* const symbol = symbols_[cursor++];
        if (symbol && !deleted_.contains(symbol))
        {
            return *symbol;
        }
    }
    return std::nullopt;
}

} // mrdocs::detail
