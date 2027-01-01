//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_INLINENAMESPACES_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_INLINENAMESPACES_HPP

#include "TagfileParser.hpp"
#include <mrdocs/Metadata/Symbol/SymbolKind.hpp>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace mrdocs::detail::tagfile {

/*  Return the namespaces a tagfile shows to be inline.

    Doxygen documents an inline namespace as a namespace of its own, such
    as `lib::v2`, and lists what it holds there. The enclosing `lib` is
    not told which of its namespaces is inline, but it lists everything
    the inline namespace holds as its own, such as `lib::widget`, though
    no compound of that name exists, unless that name is a namespace,
    which other headers may have opened and so given a compound.

    A namespace `P::I` is a candidate when it lists at least one class or
    namespace `P::I::Y` and `P` lists the matching `P::Y` for every one
    of them. One of those `P::Y` may be a namespace that has a compound
    of its own, but at least one must have none, as a lone nested
    `detail` says nothing about the namespace that holds it.

    A candidate is inline when it alone supplies some name `P` lists
    that has no compound of its own, so a tolerated namespace such as a
    `detail` decides nothing. A namespace that `P` lists everything of
    still competes for those names when a clash with a class or function
    keeps it from being a candidate. A sibling that holds the same names,
    as an old version namespace may, supplies nothing of its own, and
    neither of two that hold the same is taken. Not taking a namespace
    loses a link, while taking the wrong one links to the wrong page.

    A namespace that holds no class or namespace of its own cannot be
    told apart from an ordinary one.

    # Example
    @code{.cpp}
    namespace lib { inline namespace v2 { class widget; } }
    @endcode
    Doxygen writes these compounds for it:
    @code{.xml}
    <compound kind="namespace"><name>lib</name>
      <class kind="class">lib::widget</class>
      <namespace>lib::v2</namespace>
    </compound>
    <compound kind="namespace"><name>lib::v2</name>
      <class kind="class">lib::v2::widget</class>
    </compound>
    <compound kind="class"><name>lib::v2::widget</name></compound>
    @endcode
    With `namespaces` holding the first two compounds, and `others` the name
    of the third:
    @code{.cpp}
    std::set<std::string, std::less<>> const found =
        inferInlineNamespaces(namespaces, others);
    bool const inlined = found.contains("lib::v2");
    assert(inlined);
    @endcode
    No compound is named `lib::widget`, and only `lib::v2` explains why `lib`
    lists it.

    @param namespaces The namespace compounds of one tagfile, with the names
    of the classes and namespaces each lists.
    @param others The compounds of the tagfile that are no namespace, keyed
    by qualified name, with their kind (only the names are used, to tell
    whether a listed name has a compound).
    @return The qualified names of the namespaces taken to be inline.

    # Complexity
    O(M log M) in the total number M of names the namespace compounds
    list, plus O(C * C * S * log S) for the parent with C nested
    namespaces and S names supplied by one of them: each name is looked up
    in the ordered set of names its parent lists and in the ordered sets
    of the names its siblings supply.
*/
std::set<std::string, std::less<>>
inferInlineNamespaces(
    std::vector<TagfileCompound> const& namespaces,
    std::unordered_map<std::string, SymbolKind> const& others);

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_INLINENAMESPACES_HPP
