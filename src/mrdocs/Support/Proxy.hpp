//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_PROXY_HPP
#define MRDOCS_LIB_SUPPORT_PROXY_HPP

#include <mrdocs/Dom.hpp>
#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>

namespace mrdocs {

/** What a DOM proxy represents: a C++ object, or a member function.

    The type is there because an object and its first member have the same
    address.
*/
struct ProxyTarget
{
    /** The address of the C++ object, or `nullptr` when that object is gone.

        The DOM object can still be there. A script keeps `f` here after it
        deletes the symbol:

        @code{.js}
        const f = ctx.corpus.lookup("lib::f");
        ctx.corpus.delete(f);
        f.name;  // undefined
        @endcode
    */
    void const* address = nullptr;

    /// The type of the C++ object, without `const`.
    std::type_index type = typeid(void);

    /** The address that tells one function of a proxy from the others.

        `corpus.lookup` and `corpus.get` have the same C++ object, and this
        member is different. It is `nullptr` when the target is the C++ object.
    */
    void const* member = nullptr;

    /** Return whether two targets are the same C++ object or function.

        It compares the address, the type and the entry of the function. An
        object and its first member have the same address, and the type tells
        them apart.
    */
    friend bool
    operator==(ProxyTarget const&, ProxyTarget const&) = default;
};

/** The state that a group of proxies shares: valid, or no longer valid.

    A script can keep a proxy after the C++ object behind it is gone:

    @code{.js}
    let kept;
    mrdocs.register_generator("one", (ctx) => { kept = ctx.corpus; });
    mrdocs.register_generator("two", (ctx) => { kept.size; });  // TypeError
    @endcode

    All the proxies that `one` reads share one state, and the code that runs
    `one` calls @ref invalidate when it returns. Each proxy checks the state
    before it reads the C++ object, so `kept.size` is an error of the script.
*/
class ProxyState
{
    std::atomic<bool> valid_ = true;
    std::string error_;

public:
    /** Construct the state of proxies that are valid.

        @param error What the error says once the proxies are not valid.
    */
    explicit
    ProxyState(std::string error);

    /** Return the state of the proxies that nobody invalidates.

        The proxies made outside of a script run share it, such as the
        `config` that the templates read.
    */
    static
    std::shared_ptr<ProxyState const> const&
    alwaysValid();

    /** End every proxy that shares the state.

        No proxy may be in use while it runs, since the C++ objects can go
        away right after it.
    */
    void
    invalidate() noexcept
    {
        valid_.store(false, std::memory_order_release);
    }

    /** Return whether the proxies are valid.
    */
    bool
    valid() const noexcept
    {
        return valid_.load(std::memory_order_acquire);
    }

    /** Throw a `std::runtime_error` when the proxies are not valid.

        @param name What the script used, such as `ctx.config`, which starts
        the text of the error.
        @param key The key of it that the script used, or an empty string.
    */
    void
    requireValid(std::string_view name, std::string_view key = {}) const
    {
        if (!valid())
        {
            throwInvalid(name, key);
        }
    }

private:
    [[noreturn]]
    void
    throwInvalid(std::string_view name, std::string_view key) const;
};

/** A DOM object, array or function that represents a C++ object it does not own.

    The target of a proxy is the C++ object it represents now. It can change,
    because a proxy can represent a place whose object moves:

    @code{.js}
    const first = f.params[0];
    f.params.push({name: "last"});  // the vector moves its elements
    first.name;                     // reads the element at its new address
    @endcode

    @li A proxy with a fixed target has a pointer to the C++ object. The one of
    `ctx.corpus` always represents the same corpus.
    @li A proxy with a dynamic target finds the C++ object for each use. The
    one of `first` finds `f`, then its parameters, then element 0, so any of
    them can move.

    Code that keeps the target of a proxy has to compare it with `target()`
    before it uses the proxy again. The script engines do that with the objects
    they already gave to a script.

    A proxy does not keep its C++ object alive. When a dynamic target is gone,
    a read gives `undefined` and a write is an error:

    @code{.js}
    f.params = [];
    first.name;        // undefined
    first.name = "x";  // error: its object is gone
    @endcode

    A fixed target has to be there while the state of the proxy is valid.

    @ref ObjectProxy and @ref ArrayProxy implement this class. A script engine
    uses only what is here.

    @see valueIdentityOf
*/
class Proxy
{
public:
    /** Destructor.
    */
    virtual ~Proxy() = default;

    /** Return the C++ object or function that the proxy represents now.
    */
    virtual ProxyTarget target() const = 0;

    /** Return the state that the proxy shares.
    */
    virtual ProxyState const& state() const noexcept = 0;

    /** Return a function of the proxy, or an undefined value.

        @param name The name of the function, such as `equals`.
    */
    virtual dom::Value function(std::string_view name) const = 0;
};

/** The identity of a DOM object, array or function in a script engine.

    An engine gives a script the object it already has when two DOM values have
    the same identity, so `symbol.doc === symbol.doc` is true although each read
    makes a new proxy.
*/
struct ValueIdentity
{
    /// The target of a proxy, or the implementation of any other value.
    ProxyTarget target;

    /** The class of the proxy.

        One symbol can have a proxy that only reads it and another that can
        change it. Both have the same target, and the class tells them apart,
        so a script never gets one in place of the other.
    */
    std::type_index implementation = typeid(void);

    /** The state that says whether the proxy is still valid.

        Each generator gets a new `ctx`, whose proxies share one state. When
        the generator ends, that state makes any use of them an error:

        @code{.js}
        let kept;
        mrdocs.register_generator("one", (ctx) => { kept = ctx.corpus; });
        mrdocs.register_generator("two", (ctx) => {
            kept.size;            // error: generator `one` has ended
            ctx.corpus.size;      // works
            kept === ctx.corpus;  // false
        });
        @endcode

        Both proxies represent the same corpus, and only their states are
        different. Without the state here, the engine would take them for the
        same value and give `kept` to `two` as its `ctx.corpus`, so that
        `ctx.corpus.size` would be an error too.

        It is `nullptr` for a value that is not a proxy.
    */
    ProxyState const* state = nullptr;

    /** Return whether two values are the same one for a script.

        It compares the target, the class and the state. Two reads of
        `symbol.doc` make two proxies with the same three, so they are equal
        and the script gets one object.

        To know only whether two proxies represent the same C++ object, compare
        their targets, as `a.equals(b)` does.
    */
    friend bool
    operator==(ValueIdentity const&, ValueIdentity const&) = default;
};

/** Return the identity of an object.

    Two objects have the same identity when a script has to see them as one:

    @code{.cpp}
    // Each read of a field makes a new proxy
    dom::Object const a = symbol.get("doc").getObject();
    dom::Object const b = symbol.get("doc").getObject();
    valueIdentityOf(a) == valueIdentityOf(b);  // true

    // These are two objects, although both are empty
    valueIdentityOf(dom::Object()) == valueIdentityOf(dom::Object());  // false
    @endcode

    A proxy has the identity of the C++ object it represents. Any other
    object, or a proxy whose C++ object is gone, has the one of its own
    implementation, so there is always an identity.

    The identity is the one of this moment. A proxy with a dynamic target
    has another one after its C++ object moves.

    @param object The object.
    @return The identity of the object now.
*/
ValueIdentity
valueIdentityOf(dom::Object const& object);

/** Return the identity of an array.

    It follows the rules of objects: two reads of `f.params` have the same
    identity, and two arrays with equal elements do not.

    @param array The array.
    @return The identity of the array now.
*/
ValueIdentity
valueIdentityOf(dom::Array const& array);

/** Return the identity of a function.

    A function of a proxy has the target of the proxy, with its own
    @ref ProxyTarget::member. Two reads of `corpus.lookup` have the same
    identity, and `corpus.lookup` and `corpus.get` do not.

    @param function The function.
    @return The identity of the function now.
*/
ValueIdentity
valueIdentityOf(dom::Function const& function);

/** Return what a value represents: a C++ object, or a member function.

    Use it to know whether two values represent the same C++ object, whatever
    the class and the state of their proxies are:

    @code{.cpp}
    ProxyTarget const target = proxyTargetOf(a);
    bool const same = target.address && target == proxyTargetOf(b);
    @endcode

    @param value The value, of any kind.
    @return The target. Its `address` is `nullptr` when the value is not a
    proxy, such as a string, or when its C++ object is gone.
*/
ProxyTarget
proxyTargetOf(dom::Value const& value);

} // mrdocs

/** Hash the target, the class and the state of a `ValueIdentity`.

    An engine keeps its script objects in a hash table, with the identity of
    each value as the key.
*/
template <>
struct std::hash<mrdocs::ValueIdentity>
{
    /// Return the hash of an identity.
    std::size_t
    operator()(mrdocs::ValueIdentity const& identity) const noexcept;
};

#endif // MRDOCS_LIB_SUPPORT_PROXY_HPP
