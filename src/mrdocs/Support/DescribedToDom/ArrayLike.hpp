//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_ARRAYLIKE_HPP
#define MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_ARRAYLIKE_HPP

#include <mrdocs/Support/Describe/Describe.hpp>
#include <concepts>
#include <ranges>
#include <string_view>
#include <type_traits>

namespace mrdocs {

/** Satisfied for a range that a script sees as an array.

    @code{.cpp}
    static_assert(array_like<std::vector<int>>);
    static_assert(array_like<std::array<int, 3>>);

    // A script reads it as text
    static_assert(!array_like<std::string>);

    // An element has no address
    static_assert(!array_like<std::vector<bool>>);

    // A script reads it as an object with the key `children`
    static_assert(!array_like<doc::ParagraphBlock>);
    @endcode

    The array finds an element by its index and makes the accessor of the
    element from its address. A described class, such as the paragraph, can be a
    range too, and its members would be lost in an array.

    @tparam R The type to check.
*/
template <class R>
concept array_like =
    std::ranges::random_access_range<R> &&
    std::ranges::sized_range<R> &&
    std::is_lvalue_reference_v<std::ranges::range_reference_t<R>> &&
    !std::convertible_to<R const&, std::string_view> &&
    !describe::has_describe_members<std::remove_cv_t<R>>::value;

} // mrdocs

#endif // MRDOCS_LIB_SUPPORT_DESCRIBEDTODOM_ARRAYLIKE_HPP
