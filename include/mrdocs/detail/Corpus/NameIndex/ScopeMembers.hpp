//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_NAMEINDEX_SCOPEMEMBERS_HPP
#define MRDOCS_API_DETAIL_CORPUS_NAMEINDEX_SCOPEMEMBERS_HPP

#include <mrdocs/ADT/UnorderedStringMap.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace mrdocs {

class Corpus;
struct Symbol;

namespace detail {

/*  The members of one scope, indexed for lookup.

    # Example
    @code{.cpp}
    namespace lib {
    struct widget {};
    void f(int);
    void f(double);
    }
    @endcode

    `index` is the `NameIndex` of the project, and `libID` is the ID of
    `lib`:
    @code{.cpp}
    Optional<ScopeMembers const&> const members = index.scopeMembers(libID);
    std::vector<ScopeMembers::Entry> const& widgets = members->byName.at("widget");
    std::vector<ScopeMembers::Entry> const& fs = members->byName.at("f");
    std::size_t const widgetCount = widgets.size();
    std::size_t const fCount = fs.size();
    assert(widgetCount == 1);
    assert(fCount == 3);
    @endcode

    The bucket `f` holds the overload set `f` and then its two functions,
    so a reference to `f` matches the three.

    Each bucket holds the members of one name, or the conversion functions,
    in the order a lookup compares them: the regular and see-below
    members first, and of those the ones declared in the scope before the ones
    declared in another, such as a member copied from an inline namespace. Each
    group is in member order, with the functions of an overload set after the
    direct members of the scope. A pick among equally good
    candidates is the first one in that order, as in a scan that tries the
    regular and see-below members first.

    `NameIndex::insert` adds a member with `insert` at the place the member
    lists of the scope give it, and `NameIndex::erase` removes it with
    `erase`, so the table is the same whatever order the members arrive
    in, which is the order of a `SymbolSet`, hashed by `SymbolID`, and not
    the order of the source. The `corpusScopeMembers_` table of `NameIndex` holds one for every
    scope, which the lookup reads to find the candidates of a component
    without walking the members of the scope.
*/
struct ScopeMembers
{
    /*  One member of a bucket, with its place in the order of the lookup.

        Sorting by the place keeps a bucket independent of the order its
        members were added in.
    */
    struct Entry
    {
        // The place of the member: in the two highest bits, whether it is a
        // dependency or implementation-defined, and whether another scope
        // declares it, then its group, its position among the direct members,
        // and its position in its overload set, as `place` and `insert` make
        // it
        std::uint64_t order = 0;
        // The member, such as the symbol of `lib::widget`
        Symbol const* symbol = nullptr;

        bool operator==(Entry const&) const = default;
    };

    /*  The groups of members in the order the lookup compares them.

        A lookup that picks the first of equally good candidates thus picks a
        direct member over a function of an overload set.
    */
    enum class Group : std::uint64_t
    {
        // A member the scope lists: `widget` of `lib`
        direct,
        // A function of an overload set the scope lists: `f(int)` of the
        // set `lib::f`
        overloadFunction
    };

    // The members of the scope by name.
    //
    // One bucket per name the scope lists, holding the member,
    // its overload set, and each function of that set, sorted by place.
    // A name no member has is absent.
    //
    // # Example
    //
    // byName["widget"] holds `widget` and byName["f"] holds the
    // set `f`, `f(int)` and `f(double)` for the `lib` above. For a `box`
    // with a set `operator+=` of two functions, byName["operator+="] holds
    // the set and the two.
    //
    // # Filled by
    //
    // insert and erase.
    //
    // # Read by
    //
    // ScopeMembers::candidates, which gives the bucket of the
    // name of a component that is no conversion.
    UnorderedStringMap<std::vector<Entry>> byName;

    // The conversion functions of the scope.
    //
    // The conversion functions and their overload sets, sorted
    // by place; empty for a scope with no conversion function.
    //
    // # Example
    //
    // For a `box` with `operator bool` and `operator int`, the two
    // functions.
    //
    // # Filled by
    //
    // insert and erase.
    //
    // # Read by
    //
    // ScopeMembers::candidates, which gives the whole vector
    // for a conversion component.
    std::vector<Entry> conversions;

    // The members a lookup steps into rather than names.
    //
    // The unscoped enums and inline namespaces among the
    // members, sorted by place without the two highest bits, so in member
    // order.
    //
    // # Example
    //
    // The unscoped enum `color` and the inline namespace `v1`
    // that `lib` lists.
    //
    // # Filled by
    //
    // insert and erase.
    //
    // # Read by
    //
    // CorpusLookupOperations::nextTransparent, which gives the walk of
    // VisibleMembersView the next of those symbols to enter.
    std::vector<Entry> transparent;

    /*  Return the place of a member in the lists of its scope, whether documented or not.

        The place does not depend on which other members the index holds:
        `f(double)`, first in the set at position 1, is at (1, 0), before
        `f(int)` at (1, 1).

        @param position The position of the member, or of its overload set,
        among the direct members of the scope.
        @param inSet The position of a function in its overload set, or 0.
        @return The place, with the two highest bits clear. `insert` sets one
        for a dependency or an implementation-defined member, and the other
        for a member of another scope.
    */
    static
    std::uint64_t
    place(Group group, std::uint32_t position, std::uint32_t inSet) noexcept;

    /*  Insert a member at a place into the buckets of its name and its kind.

        `scope` is the scope of this table.

        The buckets stay sorted by place, and a member already at that place
        is not added again. It takes O(b) for the b members of the largest
        bucket it joins.
    */
    void
    insert(SymbolID const& scope, Symbol const& member, std::uint64_t place);

    /*  Erase a member at a place from every bucket `insert` put it in.

        An empty bucket is removed, so a table that loses what it gained
        equals the table before. The member has the name and kind it had when
        it was added, since a symbol is erased before it changes.
    */
    void
    erase(SymbolID const& scope, Symbol const& member, std::uint64_t place);

    /*  Return the members of a bucket for a component.

        They are in the order of the lookup, without repeats. A conversion
        component such as `operator bool` gives every conversion function, so
        also `operator int`.

        @return The members, valid until the table changes.
    */
    std::span<Entry const>
    candidates(ParsedRefComponent const& component) const;

    /*  Shrink the buckets and lists of the table to their size, and the table of names to its buckets.
    */
    void
    shrink_to_fit();
};

/*  The scopes that list one member, with where the member goes in the table of each.

    # Example
    The project declares:
    @code{.cpp}
    namespace lib {
    struct base { void f(); };
    struct derived : base {};
    void g(int);
    void g(char);
    }
    @endcode

    `scopesThatList` of its `NameIndex`, `index`, returns the entries of a
    `MemberScopes`. With `fID`, the ID of `lib::base::f`:
    @code{.cpp}
    std::span<MemberScopes::Entry const> const scopes =
        index.scopesThatList(fID);
    std::size_t const count = scopes.size();
    assert(count == 2); // `lib::base` and `lib::derived`
    @endcode

    # Contents of an entry
    In general, a `MemberScopes` has one entry for each scope that lists
    the member: the scope, the group of the member in it, its position in
    the group and, for an overload, its position in the set. The
    entries are read back by ID, in any order.

    In the project above:

    1. The member lists: `lib` lists `base`, `derived` and the overload
       set `g`, since a namespace lists its records before its functions.
       `lib::base` lists `f`. `lib::derived` lists `f` too, the same ID,
       since the default `inherit-base-members` lists the members of a
       base that is not a dependency by reference. The set `g` lists
       `g(char)` before `g(int)`, as the default `sort-members` orders
       them.
    2. The entries, as (scope, group, position, position in set):
       @code{.txt}
       lib::base::f  (lib::base, direct, 0, 0)
                     (lib::derived, direct, 0, 0)
       g(char)       (lib, overloadFunction, 2, 0)
       g(int)        (lib, overloadFunction, 2, 1)
       @endcode

    The group, the position and the position in the set order a bucket.
    With `struct stat {}; int stat(char const*);` in `lib`, both are
    direct members, and the struct comes first because `lib` lists its
    records before its functions.

    # Reason for storing the entries
    An entry is stored because `erase` of `lib::base::f` must remove it
    from the table of `lib::derived` too, and nothing on `f` names
    `lib::derived`. The corpus inserts its symbols in the order of their
    hashed IDs, so `lib::derived` can arrive before `f`. It then leaves an
    entry under the ID of `f`, so `insert` of `f` places it with one hash
    lookup.

    # Storage
    `NameIndex::corpusMemberScopes_` holds one per member that a scope in
    the index lists, whether the index holds the member or not, keyed by
    the ID of the member.
*/
struct MemberScopes
{
    /*  One scope that lists a member, with the place the member has in its table.

        For `g(int)`, the second function of the set `g` that `lib` lists
        first, it is `{libID, Group::overloadFunction, 0, 1}`.
    */
    struct Entry
    {
        // The ID of the scope that lists the member, such as `lib`
        SymbolID scope;
        // The group of the member in the scope
        ScopeMembers::Group group = ScopeMembers::Group::direct;
        // The position of the member, or of its overload set, among the
        // members the scope lists
        std::uint32_t position = 0;
        // The position of a function in its overload set, or 0
        std::uint32_t inSet = 0;

        auto operator<=>(Entry const&) const = default;
    };

    // The scopes that list the member, sorted.
    //
    // One entry per scope and place, without repeats.
    //
    // # Example
    //
    // For `lib::base::f` in the project above, the entries of
    // `lib::base` and `lib::derived`.
    //
    // # Filled by
    //
    // insert and erase.
    //
    // # Read by
    //
    // NameIndex::insert and NameIndex::erase, which place the
    // member in, or remove it from, the table of each scope.
    std::vector<Entry> entries;

    /*  Add an entry, unless the member has it.
    */
    void
    insert(Entry const& entry);

    /*  Remove an entry, if the member has it.

        @param entry The entry.
    */
    void
    erase(Entry const& entry);

    /*  Tell whether the member has no entry.
    */
    bool
    empty() const noexcept;

    /*  Shrink the entries of the member to their size.
    */
    void
    shrink_to_fit();
};

} // detail

} // mrdocs

#endif // MRDOCS_API_DETAIL_CORPUS_NAMEINDEX_SCOPEMEMBERS_HPP
