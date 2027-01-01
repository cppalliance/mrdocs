//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/IndexedVector.hpp>
#include <mrdocs/detail/Corpus/StringPool.hpp>
#include <mrdocs/detail/Corpus/TagfileEntry.hpp>
#include <test_suite/test_suite.hpp>
#include <cstddef>
#include <cstdint>

namespace mrdocs::detail::tagfile {

/*  Read the capacity of an `IndexedVector`, its friend, from its private member.
*/
struct IndexedVectorTestAccess
{
    /*  Return the number of rows the vector can hold before it allocates again. */
    template <class Index, class T>
    static std::size_t
    capacity(IndexedVector<Index, T> const& vector) noexcept
    {
        return vector.values_.capacity();
    }
};

/*  Return the number of strings the list of a pool can hold before it allocates again.

    It is here because only this file defines `IndexedVectorTestAccess`.
*/
std::size_t
stringListCapacity(StringList const& strings) noexcept
{
    return IndexedVectorTestAccess::capacity(strings);
}

/*  Return the number of entries the list of an index can hold before it allocates again.

    It is here because only this file defines `IndexedVectorTestAccess`.
*/
std::size_t
tagfileEntriesCapacity(
    IndexedVector<EntryIndex, TagfileEntry> const& entries) noexcept
{
    return IndexedVectorTestAccess::capacity(entries);
}

} // mrdocs::detail::tagfile

namespace mrdocs {

using detail::tagfile::IndexedVectorTestAccess;

/*  A position type of the tests, shaped like `EntryIndex` and `StringIndex`.
*/
enum class A : std::uint32_t {};

/*  A second position type, which a vector indexed by `A` must refuse.
*/
enum class B : std::uint32_t {};

/*  The template the tests exercise.
*/
using detail::tagfile::IndexedVector;

/*  Satisfied when `v[A{}]` is a valid expression.
*/
template <class Vector>
concept ReadsAtA = requires(Vector v) { v[A{}]; };

/*  Satisfied when `v[B{}]` is a valid expression, which it must not be for a vector indexed by `A`.
*/
template <class Vector>
concept ReadsAtB = requires(Vector v) { v[B{}]; };

/*  The vector accepts a position of its own type and refuses `B{}`.

    The checks go through concepts so the expression depends on a template
    parameter: written out, an invalid one is an error rather than `false`.
*/
static_assert(ReadsAtA<IndexedVector<A, int>>);
static_assert(!ReadsAtB<IndexedVector<A, int>>);

/*  The unit test of `IndexedVector`. */
struct IndexedVectorTest
{
    /*  Two rows pushed in order take the positions `A{0}` and `A{1}`.
    */
    void
    testReadsPosition()
    {
        IndexedVector<A, int> values;
        values.push_back(10);
        values.push_back(20);
        // The row at A{1} is the second value pushed
        BOOST_TEST(values[A{1}] == 20);
        BOOST_TEST(values.size() == 2);
        BOOST_TEST(IndexedVectorTestAccess::capacity(values) >= 2);
    }

    /*  Run the suite.
    */
    void
    run()
    {
        testReadsPosition();
    }
};

TEST_SUITE(
    IndexedVectorTest,
    "clang.mrdocs.detail.Corpus.IndexedVector");

} // mrdocs
