//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_NAMENODE_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_NAMENODE_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/detail/Corpus/TagfileEntry.hpp>
#include <compare>
#include <concepts>

namespace mrdocs {

struct Symbol;

namespace detail {

/*  A declaration found by a lookup: a symbol of the corpus, an entry of a tagfile, both, or nothing.

    @code{.cpp}
    // The library, in a tagfile
    namespace lib
    {
        struct widget;
        struct error;
    }

    // The project, which sees `lib::widget` in a header
    struct panel : lib::widget {};
    @endcode

    | Declaration   | Symbol | Entry |
    |---------------|--------|-------|
    | `panel`       | yes    | no    |
    | `lib::error`  | no     | yes   |
    | `lib::widget` | yes    | yes   |

    A node can have only the symbol of `lib::widget` too.
    `UnionLookupOperations::entryOf` finds the entry when it is needed.
*/
class NameNode
{
    // The symbol, or null
    Symbol const* symbol_ = nullptr;

    // The position of the entry in the index of the tagfiles, or nothing
    Optional<tagfile::EntryIndex> entry_;

public:
    /*  Construct an empty node, for a lookup that found nothing. */
    NameNode() = default;

    /*  Construct the node of a symbol, which is empty for a null pointer. */
    explicit
    NameNode(Symbol const* const symbol) noexcept
        : symbol_(symbol)
    {
    }

    /*  Construct the node of an entry of a tagfile, which is empty for no entry. */
    explicit
    NameNode(Optional<tagfile::EntryIndex> entry) noexcept
        : entry_(entry)
    {
    }

    /*  Construct the node of a symbol and an entry.

        The entry can be another one than the name of the symbol gives. For a
        reference to `lib::box<int>`, the corpus can have only `lib::box`, and a
        tagfile the entry of `lib::box<int>`.
    */
    NameNode(
        Symbol const* const symbol,
        Optional<tagfile::EntryIndex> entry) noexcept
        : symbol_(symbol)
        , entry_(entry)
    {
    }

    /*  Return the symbol, or null. */
    Symbol const*
    symbol() const noexcept
    {
        return symbol_;
    }

    /*  Return the entry, or nothing.

        A tagfile can still have an entry for the symbol of the node, which
        `UnionLookupOperations::entryOf` finds.
    */
    Optional<tagfile::EntryIndex>
    entry() const noexcept
    {
        return entry_;
    }

    /*  Return whether the node has a symbol or an entry. */
    explicit
    operator bool() const noexcept
    {
        return symbol_ != nullptr || entry_.has_value();
    }

    /*  Compare the symbols, and then the entries.

        Two nodes with the same symbol and other entries are different, since they
        can have other members.
    */
    auto operator<=>(NameNode const&) const = default;
};

/*  Return the symbol of a node, or null when it has none, as an entry of a tagfile. */
inline
Symbol const*
symbolOf(Symbol const* const node) noexcept
{
    return node;
}

inline
Symbol const*
symbolOf(Optional<tagfile::EntryIndex> const&) noexcept
{
    return nullptr;
}

inline
Symbol const*
symbolOf(NameNode const& node) noexcept
{
    return node.symbol();
}

/*  Return a node with the symbol of one node and the entry of another.

    Only a `NameNode` can have both. For another type, the result is the first
    node, or the second one when the first is empty.
*/
template <class Node>
Node
joined(Node const& symbol, Node const& entry)
{
    if constexpr (std::same_as<Node, NameNode>)
    {
        return NameNode(symbol.symbol(), entry.entry());
    }
    else
    {
        return symbol ? symbol : entry;
    }
}

} // detail

} // mrdocs

#endif // MRDOCS_LIB_DETAIL_CORPUS_NAMENODE_HPP
