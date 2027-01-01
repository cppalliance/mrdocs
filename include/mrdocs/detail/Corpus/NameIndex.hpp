//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_NAMEINDEX_HPP
#define MRDOCS_API_DETAIL_CORPUS_NAMEINDEX_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/detail/Corpus/NameIndex/ScopeMembers.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace mrdocs {

class Corpus;
struct Symbol;

namespace detail {

/*  Read the private state of a `NameIndex` in its unit test, where alone it is defined.
*/
struct NameIndexTestAccess;

/*  Index the members of a corpus by name.

    # Example
    @code{.cpp}
    namespace lib {
    struct widget { void show(); };
    }
    @endcode

    With `corpus`, the corpus of this project, and `libID`, the ID of `lib`:
    @code{.cpp}
    NameIndex index;
    index.insert(corpus.globalNamespace(), corpus);
    for (Symbol const& symbol: corpus)
    {
        index.insert(symbol, corpus);
    }
    Optional<ScopeMembers const&> const members = index.scopeMembers(libID);
    bool const listed = members->byName.contains("widget");
    assert(listed);
    @endcode

    # Limits of the corpus
    The index keeps what the corpus indexed by ID cannot answer in constant
    time. A lookup of `lib::widget` asks for:

    - the members of the global namespace for the name `lib`
    - the members of `lib` for the name `widget`,

    which the corpus gives only by comparing every member of each context in O(n),
    so `corpusScopeMembers_` hashes the members of every scope by name in O(1).

    The index also keeps track of the reverse relationship: the scopes on which
    each member is listed. The corpus inserts its symbols in the order of a
    `SymbolSet`, hashed by `SymbolID`, so a scope can arrive before or after its
    members. A member that arrives after its scope finds where it goes, and a
    member that leaves finds every table it is in, also in O(1).
    This is important to make insert and erase operations fast, so the index
    can be updated one symbol at a time.

    # Facts left out
    The index keeps what the lists of members say, and nothing a lookup
    finds. In this project:

    @code{.cpp}
    struct middle {};
    namespace lib {
    struct middle {};
    struct derived : middle {};
    }
    @endcode

    `lib::derived` can arrive before `lib::middle`, and a base kept in the
    index would be `::middle` until `lib::middle` arrives. The lookup that
    needs the base finds it when it reads the class, so a symbol that
    arrives or leaves changes the tables of the scopes that list it and
    nothing else.

    # Insert and erase
    The index can be updated one symbol at a time. `insert` adds a symbol
    to the members of each scope that lists it, the `ScopeMembers` that
    `scopeMembers` returns, and `erase` removes it. To change a symbol the
    index holds, erase it, change it, and insert it again. The tables after
    a set of insertions do not depend on their order.

    # Complexity
    With n symbols, inserting every symbol is O(n), inserting or erasing
    one is O(b + e) for the b members of the scope with its name and the e
    scopes that list it, and the index takes O(n) memory. A scope that
    arrives adds the members it lists, which n counts. Every read is one
    hash lookup.
*/
class NameIndex
{
    friend struct NameIndexTestAccess;

    // The members of every scope in the corpus, hashed by name.
    //
    // One ScopeMembers per namespace, record or enum the index
    // holds, keyed by its SymbolID.
    //
    // # Example
    //
    // For this project, read with `inline-namespace-members:
    // keep`, the table holds the members of the global namespace, of
    // `lib`, of `lib::v1` and of `lib::widget`:
    //
    // ```cpp
    // namespace lib {
    // inline namespace v1 { void g(); }
    // struct widget { void show(); void show(int); };
    // }
    // ```
    //
    // A doc comment in `lib` that writes `@ref g` asks the members of
    // `lib` for the bucket `g`. `lib` lists no `g`, but it lists the
    // inline namespace `v1`, a transparent member, so the lookup steps
    // into the members of `v1`, finds `g`, and lands on `lib::v1::g`. A
    // `@ref widget::show` asks the members of `widget` for the bucket
    // `show`, which holds the overload set and both functions, the set
    // first, so it finds the set `lib::widget::show`.
    //
    // # Cost of a lookup
    //
    // allMembers(lib) is lazy and in tranche order, so finding
    // `widget` means comparing every member's name; here
    // byName["widget"] is a single hash lookup.
    //
    // # Filled by
    //
    // insert, which adds a member to the tables of the scopes
    // that list it and makes the table of a scope, and erase, which
    // removes them.
    //
    // # Read by
    //
    // The lookup, before it steps into a scope.
    std::unordered_map<SymbolID, ScopeMembers> corpusScopeMembers_;

    // The scopes that list each member, the reverse index of corpusScopeMembers_.
    //
    // One MemberScopes per member a scope in the index lists,
    // keyed by the ID of the member, including members the corpus does
    // not hold yet, since it inserts its symbols in the order of their
    // hashed IDs and not scope by scope. Each entry names a scope and where the member goes
    // in its table.
    //
    // # Example
    //
    // For this project, read with the defaults:
    //
    // ```cpp
    // namespace lib {
    // struct base { void f(); };
    // struct derived : base {};
    // void g(int);
    // void g(char);
    // }
    // ```
    //
    // `lib` lists `base`, `derived` and the overload set `g`;
    // `lib::base` and `lib::derived` both list `f`; the set lists
    // `g(char)` and `g(int)`. So the ID of `lib::base::f` maps to
    // (`lib::base`, direct, 0, 0) and (`lib::derived`, direct, 0, 0),
    // the ID of `g(char)` to (`lib`, overloadFunction, 2, 0), and the
    // ID of `g(int)` to (`lib`, overloadFunction, 2, 1).
    //
    // # Stored places
    //
    // erase of `lib::base::f` must leave the table of `lib::derived`,
    // and nothing on `f` names `lib::derived`; `lib::derived` arriving
    // before `f` leaves an entry under the ID of `f`, so insert of `f`
    // places it with one hash lookup.
    //
    // # Filled by
    //
    // insert and erase of a scope or an overload set.
    //
    // # Read by
    //
    // insert of a member, to place a member that arrives after a
    // scope that lists it, a derived class included; and erase of a
    // member, to remove it from every table, scopes other than its parent
    // included.
    std::unordered_map<SymbolID, MemberScopes> corpusMemberScopes_;

public:
    /*  Add a symbol to the tables of the scopes that list it.

        The symbol joins the table of every scope that lists it. A scope
        gets a table of its own with the members the corpus holds. The
        functions of an overload set join the table of the scope of the set.

        Symbols may be inserted in any order. To change a symbol the index
        holds, erase it, change it, and insert it again: the index reads the
        name and kind of the symbol when it leaves the tables.

        @pre The corpus holds the symbol, no lookup runs during the call,
        and the index does not hold the symbol.

        @param symbol The symbol, which the index points to.
        @param corpus The corpus, which gives the symbols by ID.

        # Complexity
        O(b + e) for the b members with its name in a scope that lists it
        and the e scopes that list it, plus the members the symbol lists
        when it is a scope.
    */
    void
    insert(Symbol const& symbol, Corpus const& corpus);

    /*  Remove a symbol from the tables of the scopes that list it.

        The symbol leaves the table of every scope that lists it, its own
        table as a scope goes, and so do the functions of an overload set.

        @pre The symbol is still alive, the corpus no longer holds it, it
        has the name, kind and members it had when it was inserted, and no
        lookup runs during the call.

        @param symbol The symbol; one the index does not hold changes
        nothing.
        @param corpus The corpus.

        # Complexity
        O(b + e) for the b members with its name in a scope that lists it
        and the e scopes that list it, plus the members the symbol lists
        when it is a scope.
    */
    void
    erase(Symbol const& symbol, Corpus const& corpus);

    /*  Return the members of a scope by name, as the table of the scope holds them.

        @return The table of the scope, or nothing when the index holds none.
    */
    Optional<ScopeMembers const&>
    scopeMembers(SymbolID const& id) const;

    /*  Return the scopes that list a member, each with the place of the member in it.

        The scopes are sorted by ID. A scope that lists the member twice has
        two elements, the first place first. With `inline-namespace-members:
        copy`, `color` of `lib::v1` has both `lib` and `lib::v1`.

        @return The scopes, valid until the index changes.
    */
    std::span<MemberScopes::Entry const>
    scopesThatList(SymbolID const& member) const;

    /*  Return the place of a member in the table of a scope, or nothing when the scope does not list it.

        A member listed more than once has the first of its places. It takes
        one hash lookup plus O(log e) for the e scopes that list the member.
    */
    Optional<std::uint64_t>
    placeIn(SymbolID const& scope, SymbolID const& member) const;

    /*  Release the spare capacity of the tables of the index.

        The tables grow one symbol at a time, and the corpus lives until the
        documentation is generated. The call changes no read.
    */
    void
    shrink_to_fit();

private:
    /*  Add a member to the table of a scope at an entry, or remove it.

        A scope with no table is skipped: the member takes its place when the
        scope arrives. It takes O(b) for the b members of the buckets it
        changes.
    */
    void
    place(
        Symbol const& member,
        MemberScopes::Entry const& entry,
        bool joins);

    /*  List the functions of an overload set in the table of the scope that lists the set, or unlist them.

        This lets a reference to `lib::f(int)` find the function in the bucket
        of `f`, after the direct members of `lib`, while the set is in the
        corpus.
    */
    void
    listSet(
        Symbol const& set,
        MemberScopes::Entry const& setEntry,
        Corpus const& corpus,
        bool lists);

    /*  Make the table of a scope with the members the corpus holds, or drop it.

        The corpus inserts its symbols in the order of their hashed IDs, so a
        scope arrives before some of its members and after others. When `lib`
        arrives after `widget`, `widget` joins the new table. A member the
        corpus does not hold yet is placed by its own `insert`.
    */
    void
    listScope(
        Symbol const& scope,
        Corpus const& corpus,
        bool lists);
};

} // detail

} // mrdocs

#endif
