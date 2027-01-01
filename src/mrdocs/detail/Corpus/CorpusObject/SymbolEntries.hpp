//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLENTRIES_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLENTRIES_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <memory>
#include <unordered_map>

namespace mrdocs::detail {

/*  The symbols that a script has an object of.

    All the objects of a symbol and of its fields share one `Entry`. A script
    keeps `f` and `f.doc`:

    @li `f.id = other` writes the ID in the entry, so `f.doc` finds `f` too.
    @li `corpus.delete(f)` clears the entry, so every field of both is
    `undefined`. That does not change when a new symbol gets the ID of `f`, or
    its address in memory.
*/
class SymbolEntries
{
public:
    struct Entry
    {
        // Null when the corpus does not hold the symbol
        Symbol const* symbol;
        SymbolID id;
    };

private:
    std::unordered_map<Symbol const*, std::shared_ptr<Entry>> entries_;

public:
    // Return the entry of a symbol of the corpus
    std::shared_ptr<Entry>
    get(Symbol const& symbol);

    // Clear the entry of a symbol the corpus gave up
    void
    erase(Symbol const& symbol);

    // Clear the entries of the symbols that the corpus does not hold, and
    // forget the ones that no object uses
    void
    update(Corpus const& corpus);

    void
    clear();
};

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_SYMBOLENTRIES_HPP
