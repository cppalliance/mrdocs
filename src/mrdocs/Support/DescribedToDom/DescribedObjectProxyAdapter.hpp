//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DESCRIBEDOBJECTPROXYADAPTER_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DESCRIBEDOBJECTPROXYADAPTER_HPP

#include "../Proxy.hpp"
#include "../ValueAccessor.hpp"
#include "detail/makeMemberWrite.hpp"
#include "detail/normalizeMemberName.hpp"
#include "detail/proxyMetaObject.hpp"
#include "detail/isPresentInDom.hpp"
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <cstddef>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mrdocs {

/** The adapter of the described C++ value of an accessor.

    The adapter holds an accessor, such as a @ref detail::PointerAccessor, which aliases
    one object, or the accessor of a field of a symbol of a corpus, which
    finds the symbol each time. Reads go through `Accessor::read`, and each
    member is converted with its own accessor, so a nested object
    or array writes the same way. Writes go through
    `Accessor::write` with the setters of the described members, and can
    target any described field of the underlying type.

    # Example
    @code{.cpp}
    struct Widget
    {
        std::string Name;
        std::string Note;
        int Count = 0;
    };
    MRDOCS_DESCRIBE_STRUCT(Widget, (), (Name, Note, Count))

    Widget w;
    detail::PointerAccessor<Widget> const accessor(&w);
    ObjectProxy proxy{DescribedObjectProxyAdapter(accessor)};
    proxy.set("name", "renamed");
    assert(w.Name == "renamed");
    @endcode

    # Target
    The target is the object that two proxies are compared by, and the accessor
    decides it. The one of a @ref detail::PointerAccessor is fixed. The one of a
    symbol of a corpus is dynamic, since its accessor finds the symbol, and then
    the field, each time.

    @tparam Accessor The class that finds the C++ value, such as
    `detail::PointerAccessor<Widget>`. The type of the value has described members.
*/
template <value_accessor Accessor>
class DescribedObjectProxyAdapter
{
    // The described type, without the constness the accessor may add
    using T = std::remove_cv_t<typename Accessor::value_type>;

    Accessor accessor_;
    std::shared_ptr<ProxyState const> state_;

public:
    /** Construct the adapter of the object of an accessor.

        The object must outlive the adapter, or the time the state is valid.

        @param accessor The accessor of the object.
        @param state The state the proxy and the proxies of its fields share.
    */
    explicit
    DescribedObjectProxyAdapter(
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
        return "object";
    }

    /** Return the object of the accessor, or `nullptr` when it is gone.
    */
    T const*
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

    /** Look up `key` among the described fields of the underlying object.

        @param object The underlying object.
        @param key The field name to look up.
        @return The field's value wrapped in a `dom::Value`, or an
                empty value when no field matches.
    */
    dom::Value
    get(T const& object, std::string_view key) const
    {
        if (key == "$meta")
        {
            return dom::Value(dom::detail::proxyMetaObject<T>());
        }
        dom::Value result;
        forEachMember(
            object,
            [&](std::string_view name, auto d, auto const&) -> bool
            {
                if (name == key)
                {
                    result = memberToDom(d);
                    return false;
                }
                return true;
            });
        return result;
    }

    /** Write `newValue` into the described field named `key`.

        Throws `std::runtime_error` when `key` is not a field of the
        underlying type, when the value cannot be converted to the
        field's declared type, or when the accessor refuses the write.
    */
    void
    set(dom::String key, dom::Value newValue)
    requires (Accessor::writable)
    {
        std::string_view const k = key.get();
        T const* const current = accessor_.read();
        if (!current)
        {
            throw std::runtime_error(formatError(
                "cannot set field '{}': its object is gone", k).reason());
        }
        auto const write =
            detail::described_write::makeMemberWrite<T>(*current, k, newValue);
        if (!write.has_value())
        {
            throw std::runtime_error(formatError(
                "field '{}' is not on this type", k).reason());
        }
        if (!*write)
        {
            throw std::runtime_error(write->error().reason());
        }
        accessor_.write(**write);
    }

    /** Return whether the underlying object has a described field named `key`.

        @param object The underlying object.
        @param key The field name to look up.
    */
    bool
    exists(T const& object, std::string_view key) const
    {
        if (key == "$meta")
        {
            return true;
        }
        bool found = false;
        forEachMember(
            object,
            [&](std::string_view name, auto, auto const&) -> bool
            {
                if (name == key)
                {
                    found = true;
                    return false;
                }
                return true;
            });
        return found;
    }

    /** Return the number of described fields on the underlying object.
    */
    std::size_t
    size(T const& object) const
    {
        // A compile-time count (describe::describedMemberCount) would be
        // cheaper but wrong: `size` must match what `get`/`visit`
        // expose, and those omit empty members (see isPresentInDom).
        // Omission depends on the runtime value, so the count is a
        // runtime walk that applies the same rule.
        std::size_t count = 1; // the synthesized `$meta`
        forEachMember(
            object,
            [&](std::string_view, auto, auto const&) -> bool
            {
                ++count;
                return true;
            });
        return count;
    }

    /** Invoke `fn` for each described field of the underlying object.

        Iteration stops when `fn` returns `false`.

        @param object The underlying object.
        @param fn Callback invoked with each field's name and value.
        @return `true` if all fields were visited, `false` if iteration
                stopped early.
    */
    bool
    visit(
        T const& object,
        std::function<bool(dom::String, dom::Value)> const& fn) const
    {
        if (!fn(dom::String("$meta"),
                dom::Value(dom::detail::proxyMetaObject<T>())))
        {
            return false;
        }
        bool moreLeft = true;
        forEachMember(
            object,
            [&](std::string_view name, auto d, auto const&) -> bool
            {
                if (!fn(dom::String(name), memberToDom(d)))
                {
                    moreLeft = false;
                    return false;
                }
                return true;
            });
        return moreLeft;
    }

private:
    /*  Invoke `fn(name, descriptor, value)` for each described member of the object.

        Walks the described base classes of `T` (depth-first) and then its
        own members, skipping the empty members (see `isPresentInDom`),
        and calls `fn` with the DOM-normalized member name, the member
        descriptor and a const reference to the member value. `fn` returns
        `bool`: `false` stops the walk early.

        @param fn A callable `bool(std::string_view name, auto d, auto const& value)`.
    */
    template <class F>
    static
    void
    forEachMember(T const& object, F&& fn)
    {
        bool keepGoing = true;
        describe::for_each_member<T>([&](auto d)
        {
            if (!keepGoing)
            {
                return;
            }
            auto const& value = object.*decltype(d)::pointer;
            if (!dom::detail::isPresentInDom(value))
            {
                return;
            }
            keepGoing = fn(
                std::string_view(dom::detail::normalizeMemberName(d.name)),
                d, value);
        });
    }

    /*  Return the DOM value of a member, which reads and writes through the accessor of the member.
    */
    template <class D>
    dom::Value
    memberToDom(D) const
    {
        return accessorToDom(makeChildAccessor(accessor_, [](auto& obj) {
            return std::addressof(obj.*D::pointer);
        }), state_);
    }
};

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DESCRIBEDOBJECTPROXYADAPTER_HPP
