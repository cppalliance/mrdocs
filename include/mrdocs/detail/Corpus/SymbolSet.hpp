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

#ifndef MRDOCS_API_DETAIL_CORPUS_SYMBOLSET_HPP
#define MRDOCS_API_DETAIL_CORPUS_SYMBOLSET_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <concepts>
#include <functional>
#include <unordered_set>
#include <utility>

namespace mrdocs::detail {

/** Hash a corpus symbol by its SymbolID, so a symbol or an ID finds it.

    `is_transparent` lets @ref SymbolSet find a symbol by a bare
    `SymbolID` with one hash lookup, without building a symbol.
*/
struct MRDOCS_DECL PolymorphicSymbolHasher
{
    using is_transparent = void;

    /** Return the hash of the SymbolID of a symbol.

        @param I The symbol to hash. It holds a value.
    */
    std::size_t
    operator()(
        Polymorphic<Symbol> const& I) const;

    /** Return the hash of a SymbolID, so an ID finds a symbol in the set.
    */
    std::size_t
    operator()(
        SymbolID const& id) const;
};

/** Compare corpus symbols by their SymbolID, so a symbol or an ID finds them.

    It is the equality of @ref SymbolSet. Two symbols are equal when their
    IDs are, and `is_transparent` lets the set compare a symbol with a bare
    `SymbolID`, so a find by ID never builds a symbol.
*/
struct MRDOCS_DECL PolymorphicSymbolEqual
{
    using is_transparent = void;

    /** Return `true` if two symbols have the same SymbolID.

        Both hold a value.
    */
    bool
    operator()(
        Polymorphic<Symbol> const& a,
        Polymorphic<Symbol> const& b) const;

    /** Return `true` if the SymbolID of a symbol is the given SymbolID.

        The symbol holds a value.
    */
    bool
    operator()(
        Polymorphic<Symbol> const& a,
        SymbolID const& b) const;

    /** Return `true` if the given SymbolID is the SymbolID of a symbol.

        The symbol holds a value.
    */
    bool
    operator()(
        SymbolID const& a,
        Polymorphic<Symbol> const& b) const;
};

/** The set of symbols a corpus owns, keyed by SymbolID.

    Each element owns one symbol of any derived type and is never null. A
    symbol and its `SymbolID` both find it, with one hash lookup.
*/
using SymbolSet = std::unordered_set<
    Polymorphic<Symbol>, PolymorphicSymbolHasher, PolymorphicSymbolEqual>;

/** Change one symbol of a @ref SymbolSet by taking its node out, changing it, and putting it back.

    The elements of an unordered set are const, because a change to the
    key of an element must move it to another bucket. This function takes
    the node of the element out of the set with `extract`, calls @p f
    with the symbol the node owns, and inserts the node again, so the set
    hashes the symbol after the change. A change of the ID is then safe:
    the symbol lands in the bucket of its new ID, or, when the set holds
    another symbol with that ID, gets its old ID back and lands in the
    bucket of the old one. When @p f throws, the node goes back to the set
    before the exception leaves.

    The symbol keeps its address: a reference to it taken before the call
    stays valid after it and shows the change. While @p f runs, the set
    does not hold the symbol, so a `find` of its ID gives the end of the
    set.

    Use it for a set no corpus holds yet, such as the one the execution
    context merges the translation units into. A symbol the corpus holds
    is changed with `Corpus::modify` instead, which also forgets the name
    lookups the corpus remembers.

    @param symbols The set that holds the symbol.
    @param it An iterator to the element of @p symbols to change.
    @param f The change, called once with the symbol as `Symbol&`.
    @return An iterator to the changed element.
*/
template <class F>
requires std::invocable<F&, Symbol&>
SymbolSet::iterator
modifySymbol(
    SymbolSet& symbols,
    SymbolSet::const_iterator it,
    F&& f)
{
    // Puts the node back when `f` returns or throws, under its old ID
    // when another symbol of the set has the ID `f` gave it
    struct Reinsert
    {
        SymbolSet& symbols;
        SymbolSet::node_type node;
        SymbolID original;
        SymbolSet::iterator& position;

        ~Reinsert()
        {
            auto result = symbols.insert(std::move(node));
            if (!result.inserted)
            {
                result.node.value()->id = original;
                result = symbols.insert(std::move(result.node));
            }
            position = result.position;
        }
    };
    SymbolSet::iterator position = symbols.end();
    {
        SymbolID const original = (*it)->id;
        Reinsert guard{symbols, symbols.extract(it), original, position};
        std::invoke(f, *guard.node.value());
    }
    return position;
}

} // mrdocs::detail

#endif // MRDOCS_API_DETAIL_CORPUS_SYMBOLSET_HPP
