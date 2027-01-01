//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DETAIL_DESCRIBEDTODOM_HPP
#define MRDOCS_LIB_SUPPORT_DETAIL_DESCRIBEDTODOM_HPP

#include "../DescribedToDom/ArrayLike.hpp"
#include "../DescribedToDom/DescribedArrayProxyAdapter.hpp"
#include "../DescribedToDom/DescribedObjectProxyAdapter.hpp"
#include "../Proxy.hpp"
#include "../Proxy/ArrayProxy.hpp"
#include "../Proxy/ObjectProxy.hpp"
#include "../ValueAccessor.hpp"
#include "PointerAccessor.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>
#include <mrdocs/Support/TypeTraits/TypeTraits.hpp>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace mrdocs::detail {

/*  Return the DOM value that a script or a template sees for the value of an accessor.

    @code{.cpp}
    struct Param
    {
        std::string Name;
        int Position = 0;
        std::vector<std::string> Notes;
    };
    MRDOCS_DESCRIBE_STRUCT(Param, (), (Name, Position, Notes))
    @endcode
    An accessor of a `Param` gives an object with the string `name`, the number
    `position` and the array `notes`. The object and the array read and write
    the `Param` through the accessor, and any other DOM value is a copy.

    | C++ value                                        | DOM value             |
    |--------------------------------------------------|-----------------------|
    | `std::string`, `bool` or an integer              | the same value        |
    | `dom::Value`, `dom::Object` or `dom::Array`      | the same value        |
    | `SymbolID`                                       | its base58 string     |
    | an enumerator of a described enum                | its `toString`        |
    | `Optional` or `Polymorphic`                      | that of its object    |
    | a pointer to a `Corpus` or to a described class  | that of its object    |
    | an `array_like` range                            | an array              |
    | a `std::map` with strings as keys                | an object             |
    | a described class with one member, a string      | that string           |
    | any other described class                        | an object             |
    | a class with its own `dom::valueFrom`            | the result of it      |

    `ExprInfo` has one member, `Written`, so a template writes `{{requires}}`
    and not `{{requires.written}}`. `NoexceptInfo` has its own `dom::valueFrom`,
    which gives the text of the `noexcept`. The object for the base of a
    hierarchy, such as `Type`, has the members of the derived class.

    The result is `undefined` when there is no value: an invalid `SymbolID`, an
    empty `Optional`, a null pointer, or an accessor with a value that is gone.
    A value of any other type gives `undefined` too.

    @param accessor The accessor of the value.
    @param state The state that the proxies of the result share.
*/
template <value_accessor Accessor>
dom::Value
accessorToDom(
    Accessor const& accessor,
    std::shared_ptr<ProxyState const> const& state =
        ProxyState::alwaysValid())
{
    using U = std::remove_cv_t<typename Accessor::value_type>;
    auto const* const pointer = accessor.read();
    if (!pointer)
    {
        return {dom::Kind::Undefined};
    }
    auto const& value = *pointer;

    if constexpr (std::is_same_v<U, std::string>)
    {
        return dom::Value(value);
    }
    else if constexpr (std::is_same_v<U, bool>)
    {
        return dom::Value(value);
    }
    else if constexpr (std::is_same_v<U, dom::Value>
        || std::is_same_v<U, dom::Object>
        || std::is_same_v<U, dom::Array>)
    {
        // Already a DOM value (e.g. the free-form generator-options /
        // transform-options maps hold dom::Object values), so pass it
        // through unchanged.
        return dom::Value(value);
    }
    else if constexpr (std::is_same_v<U, SymbolID>)
    {
        if (value == SymbolID::invalid)
        {
            return {dom::Kind::Undefined};
        }
        return dom::Value(toBase58Str(value));
    }
    else if constexpr (std::is_pointer_v<U> && (std::is_same_v<std::remove_cv_t<std::remove_pointer_t<U>>, Corpus> || describe::has_describe_members<std::remove_cv_t<std::remove_pointer_t<U>>>::value))
    {
        if (!value)
        {
            return {dom::Kind::Undefined};
        }
        if constexpr (std::is_same_v<std::remove_cv_t<std::remove_pointer_t<U>>, Corpus>)
        {
            return dom::valueFrom(std::as_const(*value));
        }
        else
        {
            return accessorToDom(
                PointerAccessor<std::remove_pointer_t<U>>(value), state);
        }
    }
    else if constexpr (std::is_integral_v<U>)
    {
        return dom::Value(static_cast<std::int64_t>(value));
    }
    else if constexpr (std::is_enum_v<U>
        && describe::has_describe_enumerators<U>::value)
    {
        return dom::Value(toString(value));
    }
    else if constexpr (mrdocs::specialization_of<U, mrdocs::Optional>)
    {
        if (!value.has_value())
        {
            // An empty optional is an absent value, which the DOM spells
            // `undefined` (as with an invalid SymbolID above), not a
            // present null.
            return {dom::Kind::Undefined};
        }
        return accessorToDom(makeChildAccessor(accessor, [](auto& optional) {
            return optional.has_value() ? std::addressof(*optional) : nullptr;
        }), state);
    }
    else if constexpr (array_like<U>)
    {
        using Adapter = DescribedArrayProxyAdapter<Accessor>;
        return dom::Value(dom::newArray<ArrayProxy<Adapter>>(
            Adapter(accessor, state)));
    }
    else if constexpr (mrdocs::specialization_of<U, std::map>)
    {
        // A string-keyed map projects to a DOM object, converting each
        // value with its own accessor (the dynamic generator-options /
        // transform-options settings, whose values are dom::Object).
        dom::Object obj;
        for (auto const& entry : value)
        {
            std::string const key = entry.first;
            obj.set(key, accessorToDom(makeChildAccessor(accessor,
                [key](auto& map) {
                    auto const it = map.find(key);
                    return it != map.end()
                        ? std::addressof(it->second) : nullptr;
                }), state));
        }
        return dom::Value(std::move(obj));
    }
    else if constexpr (mrdocs::specialization_of<U, mrdocs::Polymorphic>)
    {
        if (value.valueless_after_move())
        {
            // A valueless polymorphic holds no object, i.e. an absent
            // value, which the DOM spells `undefined`, not a present null.
            return {dom::Kind::Undefined};
        }
        return accessorToDom(makeChildAccessor(accessor, [](auto& polymorphic) {
            return polymorphic.valueless_after_move()
                ? nullptr : std::addressof(*polymorphic);
        }), state);
    }
    else if constexpr (tagged_base<U>)
    {
        dom::Value result;
        visit(value, [&]<class Concrete>(Concrete const&)
        {
            // The accessor of the derived object, as constant as this one
            auto concrete = makeChildAccessor(accessor,
                []<class Base>(Base& base) {
                    using Q = std::conditional_t<
                        std::is_const_v<Base>, Concrete const, Concrete>;
                    return base.Kind == Concrete::kind_id
                        ? static_cast<Q*>(std::addressof(base)) : nullptr;
                });
            using Adapter = DescribedObjectProxyAdapter<decltype(concrete)>;
            result = dom::Value(dom::newObject<ObjectProxy<Adapter>>(
                Adapter(std::move(concrete), state)));
        });
        return result;
    }
    else if constexpr (describe::isSingleStringObject<U>)
    {
        // A described struct whose only described member is a string
        // collapses to that string, exactly as the XML writer emits it
        // (see describe::isSingleStringObject). E.g. ExprInfo becomes
        // its written expression, so a template writes `{{requires}}`
        // rather than `{{requires.written}}`.
        dom::Value result;
        describe::for_each_member<U>(
            [&](auto d) { result = dom::Value(value.*d.pointer); });
        return result;
    }
    else if constexpr (describe::has_describe_members<U>::value)
    {
        using Adapter = DescribedObjectProxyAdapter<Accessor>;
        return dom::Value(dom::newObject<ObjectProxy<Adapter>>(
            Adapter(accessor, state)));
    }
    else if constexpr (dom::HasValueFromWithoutContext<U>)
    {
        // A non-described value type that knows how to convert itself
        // to a dom scalar (e.g. NoexceptInfo -> its "noexcept(...)"
        // string).
        return dom::valueFrom(value);
    }
    else
    {
        return {dom::Kind::Undefined};
    }
}

// The two adapters need an accessor, and `PointerAccessor` is the simplest one
static_assert(object_proxy_adapter<
    DescribedObjectProxyAdapter<PointerAccessor<RecordSymbol>>>);
static_assert(array_proxy_adapter<
    DescribedArrayProxyAdapter<PointerAccessor<std::vector<Param>>>>);

} // mrdocs::detail

#endif // MRDOCS_LIB_SUPPORT_DETAIL_DESCRIBEDTODOM_HPP
