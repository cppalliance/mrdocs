//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_VISIBLEMEMBERSVIEW_HPP
#define MRDOCS_API_DETAIL_CORPUS_VISIBLEMEMBERSVIEW_HPP

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

namespace mrdocs::detail {

/*  Require the steps of one walk over the visible members of a scope.

    `CorpusLookupOperations` and `tagfile::TagfileIndex` give the members a
    scope lists under a name and its transparent members. `Corpus` does
    not match, since these steps are of use to a lookup alone.

    A default `Node` is empty and means no node found.

    @tparam S The type to test.
*/
template <class S>
concept VisibleMembersSource = requires(
    S const& source,
    typename S::Node const node,
    typename S::SearchedName const& name)
{
    // A scope or a member: `lib` or `lib::g`, and empty for no node
    requires std::default_initializable<typename S::Node>;
    requires std::equality_comparable<typename S::Node>;
    { static_cast<bool>(node) };
    // The members directly in a scope that the name can match: the
    // functions `g` of `lib`, empty when it lists none
    { source.directMembers(node, name) } -> std::ranges::contiguous_range;
    { source.directMembers(node, name) } -> std::ranges::sized_range;
    // Borrowed, since the view keeps a span of the elements after the call
    // returns
    { source.directMembers(node, name) } -> std::ranges::borrowed_range;
    // The node of an element, empty for one the name does not find. The
    // element is const, as in the span the view keeps
    { source.matching(std::as_const(
        *std::ranges::begin(source.directMembers(node, name))), name) } ->
        std::same_as<typename S::Node>;
    // The transparent member a scope lists after another one: `lib::b` after
    // `lib::a`, and empty after the last one
    { source.nextTransparent(node, node) } ->
        std::same_as<typename S::Node>;
};

/*  The visible members of a scope with a name, found one at a time.

    The visible members of a scope are the members it lists and those of its
    transparent members, at any depth. The transparent members are its
    inline namespaces and unscoped enums: as Clang says of these contexts,
    what they hold is visible in the scope around them. Access plays no
    part: a private member is visible.

    The view reads the scopes from a source: the corpus, through
    `CorpusLookupOperations`, or the tagfiles, through `TagfileIndex`. The
    `visibleMembers` function of each source returns one, and the lookup of
    `src/mrdocs/detail/Corpus/Lookup.hpp` iterates it for each component of
    a name.

    # Example
    The project declares inline namespaces inside an inline namespace, and
    another one after them:
    @code{.cpp}
    namespace lib {
    void g();
    inline namespace a {
        void g();
        inline namespace detail { void g(); }
    }
    inline namespace b { void g(); }
    }
    @endcode

    The namespace `lib` lists one `g`, and four are visible in it. With
    `corpus`, the corpus of the project, and `index`, its `NameIndex`:
    @code{.cpp}
    CorpusLookupOperations const source(corpus, index);
    Symbol const* const lib = findByQualifiedName(source, "lib");
    ParsedRefComponent component;
    component.Name = "g";
    CorpusLookupOperations::VisibleMembersView const found =
        source.visibleMembers(lib, component);
    std::vector<std::string> names;
    for (Symbol const* const member: found)
    {
        std::string const name = qualifiedName(source, member);
        names.push_back(name);
    }
    std::vector<std::string> const expected{
        "lib::g", "lib::a::g", "lib::a::detail::g", "lib::b::g"};
    assert(names == expected);
    @endcode

    # Limits of standard views
    Two functions read one level each, and a chain of standard views joins
    them:
    @code{.cpp}
    // The inline namespaces a scope lists: `a` and `b` for `lib`
    std::vector<Symbol const*> inlineNamespaces(Symbol const* scope);

    // The members named `g` a scope lists: `a::g` for `a`
    std::vector<Symbol const*> membersNamedG(Symbol const* scope);

    std::ranges::join_view found(
        inlineNamespaces(lib) | std::views::transform(membersNamedG));
    @endcode

    The chain gives `a::g` and `b::g`, two of the four, since it reads the
    level below `lib` alone. `lib::g` takes one more read, of `lib` itself.
    `a::detail::g` takes one more `join_view` in the type of `found`, and so
    does each deeper level. The type fixes the number of levels, and a
    project nests its namespaces to any depth, so this view is a type of
    ours.

    # Order
    The view gives the members the scope lists, then those of each
    transparent member, in the order the scope lists them, each before the
    ones inside it. For the example:
    @code{.txt}
    step  current scope  member         then
    1     lib            lib::g         enters a, the first one inside lib
    2     lib::a         a::g           enters detail, the first inside a
    3     a::detail      a::detail::g   none inside detail and none after it
                                        in a, and b comes after a in lib
    4     lib::b         b::g           none inside b and none after it in
                                        lib, the scope asked for: the end
    @endcode

    Step 3 needs no list of the scopes left to read: the iterator records the
    scopes it entered, each with the scope it entered it from, and the source
    gives the transparent member after `a` in `lib`. The record also keeps
    the walk from entering a scope twice, when two scopes list it or two
    scopes list each other. A scope that lists no member with the name gives
    none, and the walk goes on.

    # Lifetime
    - The source must outlive the view, which keeps its address.
    - The corpus and the `NameIndex` must outlive a
      `CorpusLookupOperations`, which keeps the address of both. A
      `TagfileIndex` is a source by itself.
    - The component must outlive the view of a `CorpusLookupOperations`,
      which keeps its address. The view of a `TagfileIndex` keeps none.
    - The view must outlive its iterators, which keep its address.

    The corpus and the tables must also stay unchanged while the view is
    read.

    @tparam Source The tables the walk reads, a `VisibleMembersSource`.
*/
template <class Source>
class VisibleMembersView
    : public std::ranges::view_interface<VisibleMembersView<Source>>
{
    // The header of the template cannot ask for it: a source names its view
    // inside its own class, where it is still incomplete and has no member
    static_assert(VisibleMembersSource<Source>);

    // The scope or member the source names: `lib` or `lib::g`
    using Node = typename Source::Node;

    // One element of the members a scope lists under the name, such as the
    // entry of one `g` of `lib`
    using Element = std::ranges::range_value_t<
        decltype(std::declval<Source const&>().directMembers(
            std::declval<Node>(),
            std::declval<typename Source::SearchedName const&>()))>;

    // The source of the scopes and their members
    Source const* source_;

    // The name looked up, in the form the source searches by: `g`
    typename Source::SearchedName name_;

    // The scope asked for, where the walk starts and ends: `lib`, or empty
    // for a view with no member
    Node root_;

public:
    /*  One place of the walk: the current scope and what is left of its members.

        The end is the iterator with no current scope.
    */
    class iterator
    {
        friend class VisibleMembersView;

        /*  A scope the walk entered, with the scope it entered it from.

            With it the walk goes back where it came from and enters no scope
            twice.
        */
        struct EnteredScope
        {
            // The scope, such as `lib::a::detail`
            Node scope;

            // The position of the scope it was entered from: 0 for the root,
            // otherwise the index of its record plus one
            std::size_t enteredFrom = 0;
        };

        // The view the iterator walks, which must outlive it
        VisibleMembersView const* view_ = nullptr;

        // The scope the walk is in, such as `lib::v1`, or empty at the end
        Node scope_{};

        // The members of the scope from the current one on
        std::span<Element const> members_{};

        // Every scope the walk entered, in the order it entered them
        std::vector<EnteredScope> enteredScopes_;

        // The position of the current scope: 0 for the root, otherwise the
        // index of its record in `enteredScopes_` plus one
        std::size_t position_ = 0;

    public:
        // The iterator gives nodes by value and can be read again
        using iterator_concept = std::forward_iterator_tag;

        // The member the iterator gives
        using value_type = Node;

        // The distance between two places
        using difference_type = std::ptrdiff_t;

        /*  Return the member.
        */
        Node
        operator*() const
        {
            return view_->source_->matching(members_.front(), view_->name_);
        }

        /*  Go to the next member, in this scope or in the next scope that has one.

            Each scope it looks at is searched among the s scopes entered so far,
            so one step that enters s scopes, none with the member, costs
            O(s * s).
        */
        iterator&
        operator++()
        {
            members_ = members_.subspan(1);
            view_->skipNonMatching(*this);
            return *this;
        }

        /*  Go to the next member and return the place before it. */
        iterator
        operator++(int)
        {
            iterator const before = *this;
            ++*this;
            return before;
        }

        /*  Return whether two iterators of one view are at the same member.

            The walk enters a scope once, so the scope and the number of
            elements left in it tell the place.
        */
        friend
        bool
        operator==(iterator const& a, iterator const& b)
        {
            return a.scope_ == b.scope_ && a.members_.size() == b.members_.size();
        }
    };

    /*  Construct the view of a name in a scope, or in no scope for an empty `root`.

        It reads nothing: `begin` enters the first scope.
    */
    VisibleMembersView(
        Source const& source,
        typename Source::SearchedName name,
        Node root)
        : source_(&source)
        , name_(std::move(name))
        , root_(std::move(root))
    {
    }

    /*  Return the place of the first member, or the end when there is none.

        Each call walks again from the scope asked for.
    */
    iterator
    begin() const
    {
        iterator result;
        if (root_)
        {
            result.view_ = this;
            enter(result, root_);
            skipNonMatching(result);
        }
        return result;
    }

    /*  Return the end of the walk, the iterator with no current scope.
    */
    iterator
    end() const
    {
        return {};
    }

private:
    /*  Make a scope the current one, at the start of its members.
    */
    void
    enter(iterator& it, Node const scope) const
    {
        it.scope_ = scope;
        it.members_ = source_->directMembers(scope, name_);
    }

    /*  Go to the first member at or after a place, entering the next scopes as needed.

        An iterator already at a member the name finds stays where it is.
    */
    void
    skipNonMatching(iterator& it) const
    {
        for (;;)
        {
            for (; !it.members_.empty(); it.members_ = it.members_.subspan(1))
            {
                if (source_->matching(it.members_.front(), name_))
                {
                    return;
                }
            }
            Node const next = nextScope(it);
            if (!next)
            {
                it.scope_ = Node{};
                return;
            }
            enter(it, next);
        }
    }

    /*  Return the scope the walk enters after the current one, or an empty node after the last one.

        It returns the first transparent member of the scope that the walk
        has not entered, or, when there is none, the next one after the scope
        in the scope it was entered from, going back up to the scope asked
        for. A scope that two scopes list, or that lists the scope asked for,
        is passed over the second time, so the walk ends for any lists.

        @param it The iterator, which records the scope this function returns.

        # Complexity
        One `nextTransparent` of the source for each member it looks at, each
        followed by an O(s) search of the s scopes entered.
    */
    Node
    nextScope(iterator& it) const
    {
        Node scope = it.scope_;
        Node previous{};
        for (;;)
        {
            Node const next = source_->nextTransparent(scope, previous);
            if (!next)
            {
                if (scope == root_)
                {
                    return {};
                }
                previous = scope;
                it.position_ =
                    it.enteredScopes_[it.position_ - 1].enteredFrom;
                scope = it.position_
                    ? it.enteredScopes_[it.position_ - 1].scope
                    : root_;
                continue;
            }
            if (next != root_ && !std::ranges::contains(
                    it.enteredScopes_, next, &iterator::EnteredScope::scope))
            {
                it.enteredScopes_.push_back({next, it.position_});
                it.position_ = it.enteredScopes_.size();
                return next;
            }
            previous = next;
        }
    }
};

} // mrdocs::detail

#endif // MRDOCS_API_DETAIL_CORPUS_VISIBLEMEMBERSVIEW_HPP
