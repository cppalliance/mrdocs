//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_PROXY_ARRAYPROXY_HPP
#define MRDOCS_LIB_SUPPORT_PROXY_ARRAYPROXY_HPP

#include "detail/ArrayOrObjectProxy.hpp"
#include <mrdocs/Dom.hpp>
#include <concepts>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace mrdocs {
namespace detail {

/** Satisfied when the writes that an adapter has take the arguments of an array.

    Both `set` and `emplace_back` are optional.
*/
template <class Adapter>
concept has_valid_element_writes =
    (!requires { &Adapter::set; } ||
        requires(Adapter& adapter, std::size_t i, dom::Value newElement)
        {
            adapter.set(i, std::move(newElement));
        }) &&
    (!requires { &Adapter::emplace_back; } ||
        requires(Adapter& adapter, dom::Value newElement)
        {
            adapter.emplace_back(std::move(newElement));
        });

} // detail

/** Satisfied when a class defines the reads of an @ref ArrayProxy.

    @li `size(object)` returns the number of elements.
    @li `get(object, i)` returns an element. The index is always in range.

    An adapter that accepts writes also defines
    `void set(std::size_t i, dom::Value newElement)` and
    `void emplace_back(dom::Value newElement)`. With any other adapter a write
    is an error.

    The adapter also satisfies @ref detail::proxy_adapter, which asks for its
    name, its C++ object and its state.

    @tparam Adapter The class to check, such as the adapter of a `std::vector`.
*/
template <class Adapter>
concept array_proxy_adapter =
    detail::proxy_adapter<Adapter> &&
    requires(
        Adapter const& adapter,
        detail::adapted_t<Adapter> const& object,
        std::size_t i)
    {
        { adapter.size(object) } -> std::same_as<std::size_t>;
        { adapter.get(object, i) } -> std::same_as<dom::Value>;
    } &&
    detail::has_valid_element_writes<Adapter>;

/** A DOM array that represents a C++ object, such as a `std::vector`.

    It is the @ref ObjectProxy of the arrays. When the C++ object is gone, the
    array is empty.

    @tparam Adapter The class that reads the C++ object.
*/
template <array_proxy_adapter Adapter>
class ArrayProxy final
    : public detail::ArrayOrObjectProxy<Adapter, dom::ArrayImpl>
{
public:
    /** Construct a proxy.

        @param adapter The adapter of the C++ object.
    */
    explicit
    ArrayProxy(Adapter adapter)
        : detail::ArrayOrObjectProxy<Adapter, dom::ArrayImpl>(
            std::move(adapter))
    {
    }

    /** Return the number of elements.
    */
    std::size_t
    size() const override
    {
        this->requireValid();
        auto const* const object = this->adapter_.object();
        return object ? this->adapter_.size(*object) : 0;
    }

    /** Return an element, or an undefined value when the index is out of range.

        @param i The index.
    */
    dom::Value
    get(std::size_t i) const override
    {
        this->requireValid();
        auto const* const object = this->adapter_.object();
        return object && i < this->adapter_.size(*object)
            ? this->adapter_.get(*object, i) : dom::Value();
    }

    /** Write an element.

        Throws `std::runtime_error` when the adapter has no `set`.

        @param i The index.
        @param newElement The new element.
    */
    void
    set(std::size_t i, dom::Value newElement) override
    {
        this->requireValid();
        if constexpr (requires(Adapter& adapter)
            { adapter.set(i, std::move(newElement)); })
        {
            this->adapter_.set(i, std::move(newElement));
        }
        else
        {
            throw std::runtime_error(
                "cannot set array element: this is a read-only view");
        }
    }

    /** Add an element at the end.

        Throws `std::runtime_error` when the adapter has no `emplace_back`.

        @param newElement The new element.
    */
    void
    emplace_back(dom::Value newElement) override
    {
        this->requireValid();
        if constexpr (requires(Adapter& adapter)
            { adapter.emplace_back(std::move(newElement)); })
        {
            this->adapter_.emplace_back(std::move(newElement));
        }
        else if constexpr (requires { &Adapter::set; })
        {
            throw std::runtime_error(
                "cannot append to array: its size is fixed");
        }
        else
        {
            throw std::runtime_error(
                "cannot append to array: this is a read-only view");
        }
    }
};

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_PROXY_ARRAYPROXY_HPP
