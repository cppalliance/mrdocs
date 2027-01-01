//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DESCRIBEDARRAYPROXYADAPTER_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DESCRIBEDARRAYPROXYADAPTER_HPP

#include "../Proxy.hpp"
#include "../ValueAccessor.hpp"
#include "ArrayLike.hpp"
#include "detail/assignFromDom.hpp"
#include "detail/buildPolymorphic.hpp"
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <mrdocs/Support/TypeTraits/TypeTraits.hpp>
#include <cstddef>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mrdocs {

/** The adapter of the range of an accessor, such as a `std::vector` or a `std::array`.

    @code{.cpp}
    std::vector<std::string> names = {"a"};
    detail::PointerAccessor<std::vector<std::string>> const accessor(&names);
    ArrayProxy proxy{DescribedArrayProxyAdapter(accessor)};
    proxy.set(0, "b");
    proxy.emplace_back("c");
    assert(names == std::vector<std::string>({"b", "c"}));
    @endcode

    A read gives the element with its own accessor, so a script can write to a
    member of it. A write goes through the accessor: in place for
    @ref detail::PointerAccessor, and through `Corpus::modify` for a field of a
    symbol. With a read-only accessor, the proxy throws on a write.

    Only a range with `push_back` can grow. For a `std::array`, the proxy throws
    when a script appends an element.

    The accessor decides whether the target is fixed or dynamic, as in
    @ref DescribedObjectProxyAdapter.

    @tparam Accessor The class that finds the range, such as
    `detail::PointerAccessor<std::vector<Param>>`.
*/
template <value_accessor Accessor>
requires array_like<std::remove_cv_t<typename Accessor::value_type>>
class DescribedArrayProxyAdapter
{
    using Range = std::remove_cv_t<typename Accessor::value_type>;
    using Element = std::ranges::range_value_t<Range>;

    static constexpr bool growable =
        requires(Range& range, Element element)
        {
            range.push_back(std::move(element));
        };

    Accessor accessor_;
    std::shared_ptr<ProxyState const> state_;

public:
    /** Construct the adapter of the range of an accessor.

        The range must outlive the adapter, or the time the state is valid.

        @param accessor The accessor of the range.
        @param state The state the proxy and the proxies of its elements share.
    */
    explicit
    DescribedArrayProxyAdapter(
        Accessor accessor,
        std::shared_ptr<ProxyState const> state =
            ProxyState::alwaysValid()) noexcept
        : accessor_(std::move(accessor))
        , state_(std::move(state))
    {
    }

    /** Return what the errors call the proxy.
    */
    std::string_view
    name() const noexcept
    {
        return "array";
    }

    /** Return the range of the accessor, or `nullptr` when it is gone.
    */
    Range const*
    object() const
    {
        return accessor_.read();
    }

    /** Return the state that the proxy shares.
    */
    std::shared_ptr<ProxyState const> const&
    state() const noexcept
    {
        return state_;
    }

    /** Return the number of elements in the range.
    */
    std::size_t
    size(Range const& range) const
    {
        return std::ranges::size(range);
    }

    /** Return element `i` as a `dom::Value`.
    */
    dom::Value
    get(Range const&, std::size_t i) const
    {
        return accessorToDom(makeChildAccessor(accessor_, [i](auto& range) {
            return i < std::ranges::size(range)
                ? std::addressof(elementAt(range, i)) : nullptr;
        }), state_);
    }

    /** Replace element `i`, or append `newElement` when `i` is the size.

        A write one past the last element appends, which is what
        `push` in JavaScript and `t[#t + 1] = v` in Lua do. Throws
        `std::runtime_error` when `i` is further out of range, when the range
        cannot grow, or when the value cannot be converted to the element type.
    */
    void
    set(std::size_t i, dom::Value newElement)
    requires (Accessor::writable)
    {
        Range const* const current = accessor_.read();
        std::size_t const currentSize =
            current ? std::ranges::size(*current) : 0;
        if constexpr (growable)
        {
            if (i == currentSize)
            {
                emplace_back(std::move(newElement));
                return;
            }
        }
        if (i >= currentSize)
        {
            throw std::runtime_error("array index out of range");
        }
        // The value may read this array, so it is converted before the
        // write
        Element fresh = elementAt(*current, i);
        Expected<void> const r = applyArrayWrite(newElement, fresh);
        if (!r)
        {
            throw std::runtime_error(r.error().reason());
        }
        accessor_.write([&](Range& range) {
            elementAt(range, i) = std::move(fresh);
        });
    }

    /** Append `newElement` to the end of the range.

        Throws `std::runtime_error` when the value cannot be converted to the
        element type.
    */
    void
    emplace_back(dom::Value newElement)
    requires (Accessor::writable && growable)
    {
        if constexpr (mrdocs::specialization_of<Element, mrdocs::Polymorphic>)
        {
            std::optional<Element> fresh;
            Expected<void> const r =
                detail::described_write::buildPolymorphic<Element>(
                    newElement, "array element",
                    [&fresh](Element&& v) { fresh.emplace(std::move(v)); });
            if (!r)
            {
                throw std::runtime_error(r.error().reason());
            }
            accessor_.write([&](Range& range) {
                range.push_back(std::move(*fresh));
            });
        }
        else if constexpr (std::is_default_constructible_v<Element>)
        {
            Element fresh{};
            Expected<void> r = detail::described_write::assignFromDom(
                fresh, "array element", newElement);
            if (!r)
            {
                throw std::runtime_error(r.error().reason());
            }
            accessor_.write([&](Range& range) {
                range.push_back(std::move(fresh));
            });
        }
        else
        {
            throw std::runtime_error(
                "array element type is not default-constructible");
        }
    }

private:
    // A random access range has an iterator, and may have no `operator[]`
    static
    auto&
    elementAt(auto& range, std::size_t const i)
    {
        return std::ranges::begin(range)[
            static_cast<std::ranges::range_difference_t<Range>>(i)];
    }

    static
    Expected<void>
    applyArrayWrite(dom::Value const& value, Element& dest)
    {
        if constexpr (mrdocs::specialization_of<Element, mrdocs::Polymorphic>)
        {
            return detail::described_write::buildPolymorphic<Element>(
                value, "array element",
                [&dest](Element&& v) { dest = std::move(v); });
        }
        else
        {
            return detail::described_write::assignFromDom(
                dest, "array element", value);
        }
    }
};

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DESCRIBEDARRAYPROXYADAPTER_HPP
