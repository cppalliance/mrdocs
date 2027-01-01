//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_NODEANDTEXT_HPP
#define MRDOCS_API_DETAIL_CORPUS_NODEANDTEXT_HPP

#include <string>

namespace mrdocs::detail {

/*  A name in a declaration, as a base class or the target of an alias: its text and its node.

    @code{.cpp}
    namespace lib { template <class T> struct box; }
    struct shape;
    struct circle : shape {};
    struct crate : lib::box<int> {};
    @endcode
    The base of `circle` has the text `shape` and the node of `shape`. A tagfile
    has only the text of a base class, so its node is empty.

    @tparam Node The node type of the source: `Symbol const*`,
    `Optional<tagfile::EntryIndex>` or `NameNode`.
*/
template <class Node>
struct NodeAndText
{
    // The node that the source has for the name, or an empty one
    Node node{};

    // The name as the declaration writes it. It is empty when the declaration
    // has no name of a symbol, as `using size = unsigned long` does
    std::string text;

    // Whether to look up `text`, and use `node` only when the lookup finds
    // nothing.
    //
    // It is false for the base of `circle`, where the node is the class. It is
    // true for the base of `crate` when `lib` is a dependency: its node can be a
    // `lib::box<int>` that is only used, and the lookup of the text finds the
    // class with a page.
    bool lookupFirst = false;
};

} // mrdocs::detail

#endif // MRDOCS_API_DETAIL_CORPUS_NODEANDTEXT_HPP
