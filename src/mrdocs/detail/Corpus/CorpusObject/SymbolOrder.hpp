//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLORDER_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLORDER_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace mrdocs::detail {

/*  The order in which the loops of a script visit the symbols of a corpus.

    The class comment of `CorpusProxyAdapter` has an example. A loop holds only
    a position in the vector, which does not shrink before `update`, so the loop
    goes on when the script adds and deletes symbols.
*/
class SymbolOrder
{
    // The symbols of the corpus and the deleted ones, or null after `clear`.
    // A symbol keeps its address when its ID changes
    std::vector<Symbol const*> symbols_;

    // The deleted symbols. They stay alive, so no new symbol gets the address
    // of one of them
    std::unordered_map<Symbol const*, Polymorphic<Symbol>> deleted_;

public:
    // The position of the first symbol a loop has not visited
    using Cursor = std::size_t;

    explicit
    SymbolOrder(Corpus const& corpus);

    // Take the symbols of the corpus again, and free the deleted ones
    void
    update(Corpus const& corpus);

    // Add a symbol of the corpus at the end
    void
    append(Symbol const& symbol);

    // Skip a symbol the corpus gave up
    void
    erase(Polymorphic<Symbol>&& symbol);

    // Skip every symbol. A loop that is running goes on with the ones added
    // later
    void
    clear();

    // Return the next symbol of a loop and move its cursor past it, or nothing
    // at the end
    Optional<Symbol const&>
    next(Cursor& cursor) const;
};

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLORDER_HPP
