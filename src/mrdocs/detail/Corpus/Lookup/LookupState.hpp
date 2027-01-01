//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_LOOKUPSTATE_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_LOOKUPSTATE_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/detail/Corpus/FunctionSignature.hpp>
#include <mrdocs/detail/Corpus/SpecializationSet.hpp>
#include <mrdocs/detail/Corpus/TemplateSignature.hpp>
#include <mrdocs/detail/Corpus/NodeAndText.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <compare>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::detail {

/*  An answer of a lookup, which can be unfinished.

    To find the base classes of a class, a lookup has to look up other names,
    and one of them can need the same base classes again. A tagfile can list
    two such classes:

    @code{.cpp}
    struct a : b::inner {};
    struct b : a::inner {};
    @endcode
    The bases of `a` need the member `inner` of `b`. `b` has no such member, so
    its bases are searched, and they need the bases of `a` again. The unfinished
    answer for `a` is already in the map of the lookup, so the search ends.

    @tparam Value The type of the answer: the base classes of a class, the
    target of an alias, or the specializations of a template.
*/
template <class Value>
struct LookupAnswer
{
    // The answer, or the part of it that is known so far. The bases of a
    // class are added one after the other. The target of an alias and a set
    // of specializations are empty until they are found.
    Value value{};

    // Whether the answer is unfinished, or comes from an unfinished one. In
    // the example, the bases of `b` come from the empty answer for `a`. Such
    // an answer is used until the bases of `a` are found, and then removed.
    bool provisional = true;
};

/*  The key of a set of specializations: the scope, the name and the kind of the template.

    @code{.cpp}
    namespace lib { template <> struct box<int>; }
    @endcode
    A tagfile can list this specialization and not the primary template
    `lib::box`. The key is then the scope `lib` and the name `box`, since there
    is no node of the template to use as the key.
*/
template <class Node>
struct SpecializedName
{
    // The scope of the template
    Node scope{};

    // The name without arguments, as `box`
    std::string name;

    // A class or a concept. Two tagfiles can list one of each with the same
    // name in the same scope
    SymbolKind kind = SymbolKind::Record;

    auto operator<=>(SpecializedName const&) const = default;
};

/*  The answers that a lookup has found so far, and the names that it is following.

    @code{.cpp}
    struct base { void draw(); };
    struct derived : base {};
    @endcode
    The lookup of `derived::draw` finds no `draw` in `derived`, so it searches
    the base classes and keeps them in `bases`:
    @code{.cpp}
    LookupState<Symbol const*> state;
    Symbol const* const found =
        resolveName(source, state, global, "derived::draw");
    bool const kept = state.bases.contains(derived);
    assert(found == draw);
    assert(kept);
    @endcode
    Each lookup has its own state, so two threads can use one corpus. A second
    lookup with the same state does not search for the base classes again.

    @tparam Node The node type of the source.
*/
template <class Node>
struct LookupState
{
    // The aliases whose target is being looked up. A tagfile lists
    // `namespace lib { using node = ::node; }` with the type `node`. Read from
    // `lib`, that name is the alias again. The alias is in this set, so the
    // lookup takes the other declaration, which is the class `::node`
    std::set<Node> followingAliases;

    // The number of alias templates that are being expanded, which has the limit
    // `maxAliasDepth`. Two alias templates of a tagfile can use each other, as
    // `wrap< T >` with the type `list< T >`, and `list< T >` with the type
    // `wrap< T >`
    std::size_t expansionDepth = 0;

    // The template parameters of the partial specialization being compared. In
    // `template <class T, int N> struct box<T*, N>`, the argument `N` stays
    // `N`, even when an enumerator has that name
    std::span<Polymorphic<TParam> const> patternParams;

    // Whether the primary template can replace an unknown specialization. A
    // link to `box<int>` can go to the page of `box`, and a base class cannot
    bool permissive = false;

    // The signatures parsed from the text of a tagfile, such as
    // `(int) const`. `cachedFunctionSignature` fills it
    std::map<Node, FunctionSignature> functions;

    // The template signatures parsed from the text of a tagfile, such as
    // `box< T * >`. The sets in `specializations` point into them.
    // `cachedTemplateSignature` fills it
    std::map<Node, TemplateSignature> templates;

    // The base classes of a class. For `struct circle : shape {}`, the class
    // `circle` has the text `shape` and the node of that class.
    // `cachedBaseClasses` fills it
    std::map<Node, LookupAnswer<std::vector<NodeAndText<Node>>>> bases;

    // The target of an alias. For `using item = widget;`, the alias `item` has
    // the node of `widget`, which is empty when no source has that class.
    // `cachedAliasTarget` fills it
    std::map<Node, LookupAnswer<Node>> aliasTargets;

    // The specializations of a class template of a tagfile.
    // `cachedSpecializations` fills it
    std::map<SpecializedName<Node>, LookupAnswer<SpecializationSet<Node>>>
        specializations;

    // Whether an answer is being computed. The provisional answers are removed
    // when the first one is ready. `computeOnce` sets it
    bool answering = false;

    // Whether the answer being computed used a provisional one, and so is
    // provisional too. `computeOnce` sets it
    bool readUnfinished = false;
};

} // mrdocs::detail

#endif
