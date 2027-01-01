//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/DescribedToDom/ArrayLike.hpp>
#include <array>
#include <list>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs {

static_assert(array_like<std::vector<int>>);
static_assert(array_like<std::vector<std::string>>);
static_assert(array_like<std::array<int, 3>>);
static_assert(array_like<std::span<int>>);
static_assert(array_like<std::span<int const>>);

// Text
static_assert(!array_like<std::string>);
static_assert(!array_like<std::string_view>);
static_assert(!array_like<char const[4]>);

// The elements have no address
static_assert(!array_like<std::vector<bool>>);

// No access by index
static_assert(!array_like<std::list<int>>);
static_assert(!array_like<std::map<std::string, int>>);

// A described class is an object, and this one is also a range
static_assert(std::ranges::random_access_range<doc::ParagraphBlock>);
static_assert(!array_like<doc::ParagraphBlock>);

static_assert(!array_like<int>);

} // mrdocs
