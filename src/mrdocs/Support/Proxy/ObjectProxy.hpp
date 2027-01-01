//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_PROXY_OBJECTPROXY_HPP
#define MRDOCS_LIB_SUPPORT_PROXY_OBJECTPROXY_HPP

#include "detail/ArrayOrObjectProxy.hpp"
#include <mrdocs/Dom.hpp>
#include <concepts>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs {
namespace detail {

/** Satisfied when an adapter has no `set`, or one that takes a key and a value.
*/
template <class Adapter>
concept has_valid_key_writes =
    !requires { &Adapter::set; } ||
    requires(Adapter& adapter, dom::String key, dom::Value newValue)
    {
        adapter.set(std::move(key), std::move(newValue));
    };

} // detail

/** Satisfied when a class defines the reads of an @ref ObjectProxy.

    @li `get(object, key)` returns the value of a key, or an undefined value.
    @li `exists(object, key)` returns whether the C++ object has a key.
    @li `size(object)` returns the number of keys.
    @li `visit(object, fn)` calls `fn` with each key and value until it returns
    `false`, and returns whether it got to the end.

    An adapter that accepts writes also defines
    `void set(dom::String key, dom::Value newValue)`. With any other adapter a
    write is an error.

    The adapter also satisfies @ref detail::proxy_adapter, which asks for its
    name, its C++ object and its state.

    @tparam Adapter The class to check, such as `CounterProxyAdapter`.
*/
template <class Adapter>
concept object_proxy_adapter =
    detail::proxy_adapter<Adapter> &&
    requires(
        Adapter const& adapter,
        detail::adapted_t<Adapter> const& object,
        std::string_view key,
        std::function<bool(dom::String, dom::Value)> const& fn)
    {
        { adapter.get(object, key) } -> std::same_as<dom::Value>;
        { adapter.exists(object, key) } -> std::same_as<bool>;
        { adapter.size(object) } -> std::same_as<std::size_t>;
        { adapter.visit(object, fn) } -> std::same_as<bool>;
    } &&
    detail::has_valid_key_writes<Adapter>;

/** A DOM object that represents a C++ object.

    An adapter knows the C++ class, and the proxy reads the C++ object through
    it each time:

    @code{.cpp}
    struct Counter { int value = 0; };

    class CounterProxyAdapter
    {
        Counter* counter_;

    public:
        explicit
        CounterProxyAdapter(Counter& counter)
            : counter_(&counter)
        {
        }

        std::string_view name() const { return "counter"; }
        Counter* object() const { return counter_; }

        std::shared_ptr<ProxyState const> const& state() const
        {
            return ProxyState::alwaysValid();
        }

        dom::Value get(Counter const& counter, std::string_view key) const
        {
            return key == "value" ? dom::Value(counter.value) : dom::Value();
        }

        bool exists(Counter const&, std::string_view key) const
        {
            return key == "value";
        }

        std::size_t size(Counter const&) const { return 1; }

        bool visit(
            Counter const& counter,
            std::function<bool(dom::String, dom::Value)> const& fn) const
        {
            return fn("value", counter.value);
        }
    };

    Counter counter;
    dom::Object const object =
        dom::newObject<ObjectProxy<CounterProxyAdapter>>(
            CounterProxyAdapter(counter));
    counter.value = 3;
    assert(object.get("value") == 3);
    @endcode

    Each function checks the state, and then calls the one of the adapter with
    the C++ object. When the C++ object is gone, the proxy has no keys.

    @tparam Adapter The class that reads the C++ object.
*/
template <object_proxy_adapter Adapter>
class ObjectProxy final
    : public detail::ArrayOrObjectProxy<Adapter, dom::ObjectImpl>
{
public:
    /** Construct a proxy.

        @param adapter The adapter of the C++ object.
    */
    explicit
    ObjectProxy(Adapter adapter)
        : detail::ArrayOrObjectProxy<Adapter, dom::ObjectImpl>(
            std::move(adapter))
    {
    }

    /** Return the value of a key, a function of the proxy, or an undefined value.

        @param key The key. A key of the C++ object comes before a function
        with the same name.
    */
    dom::Value
    get(std::string_view key) const override
    {
        this->requireValid(key);
        if (auto const* const object = this->adapter_.object())
        {
            dom::Value value = this->adapter_.get(*object, key);
            if (!value.isUndefined())
            {
                return value;
            }
        }
        return this->function(key);
    }

    /** Write the value of a key.

        Throws `std::runtime_error` when the adapter has no `set`.

        @param key The key.
        @param newValue The new value.
    */
    void
    set(dom::String key, dom::Value newValue) override
    {
        this->requireValid(key.get());
        if constexpr (requires(Adapter& adapter)
            { adapter.set(std::move(key), std::move(newValue)); })
        {
            this->adapter_.set(std::move(key), std::move(newValue));
        }
        else
        {
            throw std::runtime_error(
                "cannot set field '" + std::string(key.get()) +
                "': this is a read-only view");
        }
    }

    /** Return whether the C++ object has a key.

        The function `equals` is not a key, so it is not listed either.

        @param key The key.
    */
    bool
    exists(std::string_view key) const override
    {
        this->requireValid(key);
        auto const* const object = this->adapter_.object();
        return object && this->adapter_.exists(*object, key);
    }

    /** Return the number of keys.
    */
    std::size_t
    size() const override
    {
        this->requireValid();
        auto const* const object = this->adapter_.object();
        return object ? this->adapter_.size(*object) : 0;
    }

    /// @copydoc dom::ObjectImpl::visit
    bool
    visit(std::function<bool(dom::String, dom::Value)> fn) const override
    {
        this->requireValid();
        auto const* const object = this->adapter_.object();
        return !object || this->adapter_.visit(*object, fn);
    }
};

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_PROXY_OBJECTPROXY_HPP
