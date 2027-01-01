//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_MAKEMEMBERWRITE_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_MAKEMEMBERWRITE_HPP

#include "assignFromDom.hpp"
#include "normalizeMemberName.hpp"
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <functional>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mrdocs::detail::described_write {

/*  Convert a value for a member of an object, and return the function that writes it.

    The object does not change. A script can write a value that reads the same
    symbol, such as `f.params = f.params`, and `Corpus::modify` takes the
    symbol out of the corpus while it changes. The value is read here, before
    that.

    @param obj The object that has the member.
    @param fieldName The name of the member, as a script writes it.
    @param newValue The new value.
    @return The function that moves the new value into an object, the error of
    the conversion, or nothing when `T` has no such member.
*/
template <typename T>
std::optional<Expected<std::function<void(T&)>>>
makeMemberWrite(
    T const& obj, std::string_view fieldName, dom::Value const& newValue)
{
    std::optional<Expected<std::function<void(T&)>>> outcome;
    if constexpr (describe::has_describe_members<T>::value)
    {
        describe::for_each(
            describe::describe_members<T>{},
            [&](auto const& descriptor)
            {
                if (outcome.has_value()) { return; }
                using Descriptor = std::decay_t<decltype(descriptor)>;
                if (dom::detail::normalizeMemberName(Descriptor::name)
                    != fieldName) { return; }
                auto fresh = obj.*Descriptor::pointer;
                Expected<void> const converted =
                    assignFromDom(fresh, fieldName, newValue);
                if (!converted)
                {
                    outcome = Unexpected(converted.error());
                    return;
                }
                outcome = std::function<void(T&)>(
                    [fresh = std::move(fresh)](T& dest) mutable {
                        dest.*Descriptor::pointer = std::move(fresh);
                    });
            });
    }
    if (outcome.has_value()) { return outcome; }
    if constexpr (describe::has_describe_bases<T>::value)
    {
        describe::for_each(
            describe::describe_bases<T>{},
            [&](auto const& descriptor)
            {
                if (outcome.has_value()) { return; }
                using BaseType =
                    typename std::decay_t<decltype(descriptor)>::type;
                auto inBase = makeMemberWrite<BaseType>(obj, fieldName, newValue);
                if (!inBase.has_value()) { return; }
                if (!*inBase)
                {
                    outcome = Unexpected(inBase->error());
                    return;
                }
                outcome = std::function<void(T&)>(std::move(**inBase));
            });
    }
    return outcome;
}

} // mrdocs::detail::described_write

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_DETAIL_MAKEMEMBERWRITE_HPP
