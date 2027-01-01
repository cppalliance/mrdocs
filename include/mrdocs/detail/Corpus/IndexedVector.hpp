//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_INDEXEDVECTOR_HPP
#define MRDOCS_API_DETAIL_CORPUS_INDEXEDVECTOR_HPP

#include <mrdocs/Support/Error/Assert.hpp>
#include <cstddef>
#include <utility>
#include <vector>

namespace mrdocs::detail::tagfile {

/*  Read the private state of an `IndexedVector` in its unit test, where alone it is defined.
*/
struct IndexedVectorTestAccess;

/*  A vector whose positions are of an enum type.

    `operator[]` takes an `Index` instead of an integer, so a position of
    one table, such as a `StringIndex` (StringPool.hpp), does not compile
    as a position of another, such as an `EntryIndex`.
*/
template <class Index, class T>
class IndexedVector
{
    static_assert(std::is_enum_v<Index>, "Index must be an enum type");

    friend struct IndexedVectorTestAccess;

    /*  The rows of the vector, in the order their positions were given.

        It is a `std::vector<T>`: `values_[0]` is the row at the first
        position and `values_[std::to_underlying(index)]` the row at
        `index`. For `entries_` of `TagfileIndex`, `values_[0]` is the
        entry of the global namespace and `values_[1]` the entry `lib` of
        the example there.

        `operator[]` reads it, and `emplace_back`, `push_back` and
        `shrink_to_fit` change it. `empty` and `size` answer from it.
        Nothing moves an element within `values_`, and a
        new row is appended after the others, which is what lets a position
        name the same element for the life of the index, however many
        tagfiles it takes.
    */
    std::vector<T> values_;

public:
    /*  Return the row at `index`, as a mutable reference.

        @pre `std::to_underlying(index) < size()`, asserted in debug builds.
        */
    T&
    operator[](Index const index) noexcept
    {
        MRDOCS_ASSERT(std::to_underlying(index) < values_.size());
        return values_[std::to_underlying(index)];
    }

    /*  Return the row at `index`, as a const reference.

        @pre `std::to_underlying(index) < size()`, asserted in debug builds.
        */
    T const&
    operator[](Index const index) const noexcept
    {
        MRDOCS_ASSERT(std::to_underlying(index) < values_.size());
        return values_[std::to_underlying(index)];
    }

    /*  Return true when the vector holds no row.
        */
    bool
    empty() const noexcept
    {
        return values_.empty();
    }

    /*  Return the number of rows the vector holds, the one at position 0 included.
        */
    std::size_t
    size() const noexcept
    {
        return values_.size();
    }

    /*  Add a default-constructed row at the end and return it.
        */
    T&
    emplace_back()
    {
        values_.emplace_back();
        return values_.back();
    }

    /*  Add a copy of `value` at the end.
        */
    void
    push_back(T const& value)
    {
        values_.push_back(value);
    }

    /*  Add `value` at the end, moving it.
        */
    void
    push_back(T&& value)
    {
        values_.push_back(std::move(value));
    }

    /*  Drop the spare capacity.

        The request is not binding.
        */
    void
    shrink_to_fit()
    {
        values_.shrink_to_fit();
    }
};

} // mrdocs::detail::tagfile

#endif // MRDOCS_API_DETAIL_CORPUS_INDEXEDVECTOR_HPP
