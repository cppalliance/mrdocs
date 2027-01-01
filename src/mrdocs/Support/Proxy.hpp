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
#include <cstddef>
#include <functional>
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

    A fixed target has to outlive the proxy.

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

    /** Return whether two values are the same one for a script.

        It compares the target and the class. Two reads of `symbol.doc` make two
        proxies with the same two, so they are equal and the script gets one
        object.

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
    the class of their proxies is:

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

/** Hash the target and the class of a `ValueIdentity`.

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
