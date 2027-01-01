//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_STRINGPOOL_HPP
#define MRDOCS_API_DETAIL_CORPUS_STRINGPOOL_HPP

#include <mrdocs/ADT/Nullable.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/detail/Corpus/IndexedVector.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::detail::tagfile {

/*  The position of a string in the `StringPool` of a `TagfileIndex`.

    A disengaged `Optional<StringIndex>` holds the sentinel in the same
    four bytes, so no other position stands for "no string".
*/
enum class StringIndex : std::uint32_t
{
};

} // mrdocs::detail::tagfile

namespace mrdocs {

/*  The null state of a `detail::tagfile::StringIndex`, so an `Optional` of one takes four bytes.

    The null value is the largest `std::uint32_t`, a position no pool
    reaches, since a pool would need four billion strings first.
*/
template <>
struct sentinel_traits<detail::tagfile::StringIndex>
{
    /*  Return the null position, the largest `std::uint32_t`.
    */
    static constexpr detail::tagfile::StringIndex
    sentinel() noexcept
    {
        return static_cast<detail::tagfile::StringIndex>(
            std::numeric_limits<std::uint32_t>::max());
    }

    /*  Return whether `v` is the null position.
    */
    static constexpr bool
    is_sentinel(detail::tagfile::StringIndex const& v) noexcept
    {
        return v == sentinel();
    }
};

} // mrdocs

namespace mrdocs::detail::tagfile {

static_assert(
    Optional<StringIndex>::is_inlined() && sizeof(Optional<StringIndex>) == 4,
    "Optional<StringIndex> must inline its sentinel in 4 bytes");

/*  The strings of a pool, stored by `StringIndex` in the order they are added.

    The separate index type stops a position in this list from being used
    to read `TagfileIndex::entries_`.
*/
using StringList = IndexedVector<StringIndex, std::string>;

/*  Read the private state of a `StringHashTable` in its unit test, where alone it is defined.
*/
struct StringHashTableTestAccess;

/*  The hash table that finds the position of a string in a `StringPool`.

    # Example
    @code{.cpp}
    StringList strings;
    StringHashTable table;
    strings.push_back("std");
    table.insert(StringIndex{0}, "std", strings);
    Optional<StringIndex> const found = table.find("std", strings);
    Optional<StringIndex> const missing = table.find("map", strings);
    assert(found == StringIndex{0});
    assert(!missing);
    @endcode

    Each slot holds the `StringIndex` of one string of the pool, or
    nothing (`std::nullopt`) when it is empty. To compare two strings or
    rehash one, the table reads the text from the pool's list of strings,
    which every call takes as `strings`. The table keeps no pointer to that
    list, so moving the pool cannot leave the table pointing at the old
    one.

    Slots use open addressing with linear probing: a string that hashes
    to a taken slot goes into the next free one. A slot holds a 4-byte
    inlined `Optional<StringIndex>`, and the table allocates no node or
    `std::string` for a string as a `std::unordered_map` does, so its
    memory follows the number of slots.

    # Search steps
    A pool holds "" at `StringIndex{0}`, "std" at `StringIndex{1}` and
    "vector" at `StringIndex{2}`, and the table has 8 slots. Say "std" and
    "vector" both hash to slot 3, and "" to slot 5. Then "vector" takes the
    next free slot after 3:

        slot:  0  1  2  3  4  5  6  7
        holds: -  -  -  1  2  0  -  -

    A search of "vector" starts at slot 3, reads `strings[StringIndex{1}]`,
    which is "std", moves on to slot 4, reads `strings[StringIndex{2}]`,
    which is "vector", and gives `StringIndex{2}`. A search of "map", if it
    hashes to slot 4, reads "vector" and "" and stops at the empty slot 6
    with nothing.
*/
class StringHashTable
{
    friend struct StringHashTableTestAccess;

    /*  The position of the string of each slot, or nothing (`std::nullopt`)
        when the slot is empty.

        The table has a power of two slots, or none before the first string.

        # Example
        @code{.cpp}
        StringList strings;
        StringHashTable table;
        strings.push_back("assign");
        table.insert(StringIndex{0}, "assign", strings);
        @endcode
        `slots_` then has 8 slots: the one `slotOf("assign")` gives holds
        `StringIndex{0}`, and the other seven hold `std::nullopt`.
    */
    std::vector<Optional<StringIndex>> slots_;

public:
    /*  Construct a table with no slots, as one before the first string. */
    StringHashTable() = default;

    StringHashTable(StringHashTable const&) = delete;

    /*  Move the slots of the table moved from into this table, leaving it
        with none.
    */
    StringHashTable(StringHashTable&&) noexcept = default;

    StringHashTable& operator=(StringHashTable const&) = delete;

    /*  Move the slots of the table moved from into this table, leaving it
        with none.
    */
    StringHashTable& operator=(StringHashTable&&) noexcept = default;

    /*  Return the position `text` is stored under, or nothing.

        @param strings The strings of the pool, by position, which tell
        whether two strings are the same.
    */
    Optional<StringIndex>
    find(
        std::string_view text,
        StringList const& strings) const noexcept;

    /*  Store `text` under the position `id`, and make room first when the table is three quarters full.

        @param id The position of `text` in `strings`, which the caller adds
        to `strings` before this call.
    */
    void
    insert(
        StringIndex id,
        std::string_view text,
        StringList const& strings);

private:
    /*  Return the hash of the text with `StringHash`, the hash
        `UnorderedStringMap` uses.

        The value is unspecified; only equal texts are guaranteed equal
        hashes. In the search of the class doc, the hash of "std" is any
        number that leaves 3 when `slotOf` divides it by the 8 slots.

        # Complexity
        O(m), where m is the length of `text`: the hash reads every
        character once.
    */
    static std::size_t
    hashOf(std::string_view text) noexcept;

    /*  Return the slot the search of a string starts at.

        It is the hash of the text modulo the number of slots. In the
        search of the class doc, it is slot 3 for both "std" and "vector":
        `find` and `insert` start there and go on to the next slots.

        # Complexity
        O(m), where m is the length of `text`: it hashes the text and takes
        the remainder.
    */
    std::size_t
    slotOf(std::string_view text) const noexcept;

    /*  Double the slot count (8 when there are none) and re-insert every
        stored position.
    */
    void
    grow(StringList const& strings);
};

/*  Read the private state of a `StringPool` in its unit test, where alone it is defined.
*/
struct StringPoolTestAccess;

/*  The strings of a tagfile index, each stored once and referred to by its
    position.

    The index adds every name, anchor file, anchor and row of text it reads
    to one pool. Each entry stores only the last part of its name, so the
    same whole string comes back often: `geom::polygon::swap` and
    `geom::circle::swap` both name "swap", and every member named `swap` of
    a tagfile takes the position of the one stored "swap". The pool shares only whole strings: "swap" and "swap_ranges" are
    two strings, each with its own characters.

    Compared with a `std::unordered_set<std::string>`, the pool keeps an
    entry small and its output stable: an entry stores the 4-byte
    `StringIndex` of its name, not an 8-byte pointer, which is what keeps
    `TagfileEntry` at 20 bytes, and a position is the same on every run, so
    the output does not depend on the addresses the allocator happened to
    give. The
    table holds positions instead of pointers into the strings because a
    short string keeps its characters inside its `std::string` object, which
    the vector moves when it grows, so a pointer to those characters would
    dangle after the next insert.

    Each string keeps its characters in the `std::string` of `strings_`: a
    short string keeps them inside the `std::string` object, and a longer
    one in a heap allocation the `std::string` owns. The vector moves its
    `std::string` objects when it grows, so a view into a short string stays
    valid while the vector does not grow. Moving the pool moves the vector
    without touching the characters, so the views a caller read before the
    move still stand. The initializer of `TagfileIndex::strings_` adds the
    empty string first, and `TagfileEntry::name` holds its position for a
    symbol with no name.

    # Example
    The strings of the member `geom::polygon::area` of the tagfile of a
    library `geom`:
    @code{.cpp}
    StringPool pool;
    StringIndex const a = pool.insert("area");
    assert(a == StringIndex{0});
    StringIndex const b = pool.insert("polygon.html");
    assert(b == StringIndex{1});
    StringIndex const again = pool.insert("area");
    assert(again == a);
    std::string_view const text = pool.str(a);
    assert(text == "area");
    Optional<StringIndex> const pos = pool.find("polygon.html");
    assert(pos == b);
    Optional<StringIndex> const missing = pool.find("perimeter");
    assert(!missing);
    @endcode
*/
class StringPool
{
    friend struct StringPoolTestAccess;

    /*  The text of each string, in the order the strings were added.

        That order is the position `insert` gives: the name `polygon` of the
        tagfile of `geom` is at the position `insert("polygon")`
        returned, and the first string of a built pool is empty.
    */
    StringList strings_;

    /*  The table that finds the position of a string by its text.

        Every call takes `strings_` so the table can compare and rehash a
        slot.
    */
    StringHashTable ids_;

public:
    /*  Construct a pool with no strings and no slots. */
    StringPool() = default;

    StringPool(StringPool const&) = delete;

    /*  Move the strings and the table of the pool moved from into this
        pool, leaving it empty.

        The characters of the strings stay where they are, so every
        `std::string_view` the pool handed out stays valid.
    */
    StringPool(StringPool&&) noexcept = default;

    StringPool& operator=(StringPool const&) = delete;

    /*  Move the strings and the table of the pool moved from into this
        pool, leaving it empty.

        The characters of the strings stay where they are, so every
        `std::string_view` the pool handed out stays valid.
    */
    StringPool& operator=(StringPool&&) noexcept = default;

    /*  Store `text` and give it the next position, unless the pool already holds it.

        @return The position of `text`, whether this call added it or an
        earlier one did.
    */
    StringIndex
    insert(std::string_view text);

    /*  Return the position of `text`, or nothing when the pool does not
        hold it.
    */
    Optional<StringIndex>
    find(std::string_view text) const;

    /*  Return the text at `id`, a position `insert` gave.

        The view is valid until the next `insert` or `shrinkToFit`: a short
        string keeps its characters inside its `std::string`, which the vector
        moves when it grows. Moving the pool keeps the views valid.
    */
    std::string_view
    str(StringIndex id) const noexcept
    {
        return strings_[id];
    }

    /*  Drop the spare room of the strings, which a later `insert` grows again.
    */
    void
    shrinkToFit()
    {
        strings_.shrink_to_fit();
    }
};

} // mrdocs::detail::tagfile

#endif // MRDOCS_API_DETAIL_CORPUS_STRINGPOOL_HPP
