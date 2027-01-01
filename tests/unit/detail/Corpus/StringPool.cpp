//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/StringPool.hpp>
#include <test_suite/test_suite.hpp>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs::detail::tagfile {

// Defined by the unit test of `IndexedVector`, the only file that defines
// `IndexedVectorTestAccess`
std::size_t
stringListCapacity(StringList const& strings) noexcept;

namespace {

/*  Return true when a string holds its characters inside the object, rather than in a heap allocation.

    The byte count of a pool adds only the characters that are not inline.
*/
bool
isInline(std::string const& s) noexcept
{
    char const* const first = reinterpret_cast<char const*>(&s);
    char const* const last = first + sizeof(s);
    std::less<char const*> const before;
    return !before(s.data(), first) && before(s.data(), last);
}

} // (anon)

/*  Compute the bytes a `StringHashTable` holds from its private member. */
struct StringHashTableTestAccess
{
    /*  Return the bytes the slots hold.

        A table of 8 slots reports 32 bytes, 8 times the 4 bytes of an
        `Optional<StringIndex>`, and that is the table a pool has after its
        first insert.
    */
    static std::size_t
    byteSize(StringHashTable const& table) noexcept
    {
        return table.slots_.capacity() * sizeof(Optional<StringIndex>);
    }
};

/*  Compute the bytes a `StringPool` holds from its private members. */
struct StringPoolTestAccess
{
    /*  Return the bytes the pool holds, counting the strings and the table.

        The count is the capacity of the list of strings, the heap
        allocation of every string longer than the inline buffer, and the
        slots of the table.
    */
    static std::size_t
    byteSize(StringPool const& pool) noexcept
    {
        std::size_t bytes =
            stringListCapacity(pool.strings_) * sizeof(std::string) +
            StringHashTableTestAccess::byteSize(pool.ids_);
        for (std::size_t i = 0; i < pool.strings_.size(); ++i)
        {
            std::string const& s =
                pool.strings_[StringIndex{static_cast<std::uint32_t>(i)}];
            if (!isInline(s))
            {
                bytes += s.capacity() + 1;
            }
        }
        return bytes;
    }
};

/*  Return the bytes the pool of a tagfile index holds.

    It is here because only this file defines `StringPoolTestAccess`.
*/
std::size_t
stringPoolByteSize(StringPool const& pool) noexcept
{
    return StringPoolTestAccess::byteSize(pool);
}

} // mrdocs::detail::tagfile

namespace mrdocs {

using detail::tagfile::StringPoolTestAccess;

/*  The unit tests of `StringPool`. */
struct StringPoolTest
{
    /*  The pool the tests build. */
    using Pool = detail::tagfile::StringPool;

    /*  The position type of the pool. */
    using Index = detail::tagfile::StringIndex;

    /*  The empty string takes the position `StringIndex{0}`, and the pool of that one string stays under a kilobyte. */
    void
    testEmptyString()
    {
        Pool pool;
        BOOST_TEST(!pool.find("").has_value());
        Index const id = pool.insert("");
        BOOST_TEST(id == Index{0});
        BOOST_TEST(pool.find("") == id);
        BOOST_TEST(pool.str(id).empty());
        // One string and eight slots stay under a kilobyte
        BOOST_TEST(StringPoolTestAccess::byteSize(pool) < 1024);
    }

    /*  The same text inserted twice takes one position and no more bytes. */
    void
    testRepeatedTextIsStoredOnce()
    {
        Pool pool;
        Index const first = pool.insert("cpp/container/vector/assign");
        std::size_t const bytes = StringPoolTestAccess::byteSize(pool);
        Index const again = pool.insert("cpp/container/vector/assign");
        BOOST_TEST(again == first);
        BOOST_TEST(StringPoolTestAccess::byteSize(pool) == bytes);
        BOOST_TEST(pool.str(again) == "cpp/container/vector/assign");
    }

    /*  A text the pool does not hold has no position.

        That holds for a part of a stored text and for a text that contains one.
    */
    void
    testMissingText()
    {
        Pool pool;
        pool.insert("cpp/container/vector");
        BOOST_TEST(!pool.find("cpp/container").has_value());
        BOOST_TEST(!pool.find("cpp/container/vector/assign").has_value());
        BOOST_TEST(!pool.find("vector").has_value());
    }

    /*  Forty inserts, `name0` to `name39`, take the next position each, in
        the order they are added, and `find` and `str` return them after the
        pool has grown its table.

        The table starts at eight slots and doubles when it is three quarters
        full, so forty strings end at 64 slots.
    */
    void
    testGrowth()
    {
        Pool pool;
        std::vector<std::string> texts;
        std::vector<Index> ids;
        for (int i = 0; i < 40; ++i)
        {
            texts.push_back("name" + std::to_string(i));
            ids.push_back(pool.insert(texts.back()));
        }
        for (int i = 0; i < 40; ++i)
        {
            BOOST_TEST(pool.find(texts[i]) == ids[i]);
            BOOST_TEST(pool.str(ids[i]) == std::string_view(texts[i]));
        }
        // Every string took the next position, in the order it was added
        for (int i = 0; i < 40; ++i)
        {
            BOOST_TEST(ids[i] == Index{static_cast<std::uint32_t>(i)});
        }
        // Forty strings grow the table to 64 slots, the third size after
        // the first eight, and the strings hold one std::string each
        BOOST_TEST(StringPoolTestAccess::byteSize(pool) >=
            64 * sizeof(Index) + 40 * sizeof(std::string));
    }

    /*  A pool that holds a thousand strings, every tenth one longer than
        the inline buffer of a `std::string`, gives the right text back for
        every position after the vector of strings has moved its elements.

        A short string keeps its characters inside its `std::string` object,
        which the vector moves, so `str` must not keep a view into the old
        one.
    */
    void
    testGrowthKeepsText()
    {
        Pool pool;
        std::vector<std::string> texts;
        std::vector<Index> ids;
        for (int i = 0; i < 1000; ++i)
        {
            // Every tenth string is longer than the inline buffer
            texts.push_back(i % 10 == 0
                ? std::string(100, 'a') + std::to_string(i)
                : "name" + std::to_string(i));
            ids.push_back(pool.insert(texts.back()));
        }
        for (int i = 0; i < 1000; ++i)
        {
            BOOST_TEST(pool.str(ids[i]) == std::string_view(texts[i]));
            BOOST_TEST(pool.find(texts[i]) == ids[i]);
        }
    }

    /*  A pool moved to another object keeps the strings and the table of
        the one it moved from: the positions the old pool gave still read
        the same text, and the pool that was moved from holds nothing.

        The characters stay where they are, and the table holds positions
        instead of pointers into the strings.
    */
    void
    testMove()
    {
        Pool pool;
        Index const id = pool.insert("cpp/container/vector/assign");
        Index const shortId = pool.insert("assign");
        std::string_view const text = pool.str(id);
        std::string_view const shortText = pool.str(shortId);
        Pool moved = std::move(pool);
        BOOST_TEST(text == "cpp/container/vector/assign");
        BOOST_TEST(shortText == "assign");
        BOOST_TEST(moved.str(id) == "cpp/container/vector/assign");
        BOOST_TEST(moved.str(shortId) == "assign");
        BOOST_TEST(moved.find("cpp/container/vector/assign") == id);
        // The pool that was moved from holds nothing, and takes strings as
        // a pool that was never built does
        BOOST_TEST(!pool.find("cpp/container/vector/assign").has_value());
        BOOST_TEST(StringPoolTestAccess::byteSize(pool) == 0);
        BOOST_TEST(pool.insert("assign") == Index{0});
        BOOST_TEST(pool.str(Index{0}) == "assign");
    }

    /*  A pool that takes a new one by assignment holds no text and gives the
        next string the position `StringIndex{0}` again.
    */
    void
    testAssignNewPool()
    {
        Pool pool;
        pool.insert("vector");
        pool = Pool();
        BOOST_TEST(!pool.find("vector").has_value());
        Index const id = pool.insert("vector");
        BOOST_TEST(id == Index{0});
        BOOST_TEST(pool.find("vector") == id);
        BOOST_TEST(pool.str(id) == "vector");
    }

    /*  Run every test of the suite. */
    void
    run()
    {
        testEmptyString();
        testRepeatedTextIsStoredOnce();
        testMissingText();
        testGrowth();
        testGrowthKeepsText();
        testMove();
        testAssignNewPool();
    }
};

TEST_SUITE(
    StringPoolTest,
    "clang.mrdocs.detail.Corpus.StringPool");

} // mrdocs
