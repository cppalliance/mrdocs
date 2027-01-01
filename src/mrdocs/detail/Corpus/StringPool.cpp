//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/StringPool.hpp>
#include <mrdocs/ADT/UnorderedStringMap.hpp>
#include <functional>

namespace mrdocs::detail::tagfile {

std::size_t
StringHashTable::
hashOf(std::string_view const text) noexcept
{
    return StringHash{}(text);
}

std::size_t
StringHashTable::
slotOf(std::string_view const text) const noexcept
{
    return hashOf(text) % slots_.size();
}

Optional<StringIndex>
StringHashTable::
find(
    std::string_view const text,
    StringList const& strings) const noexcept
{
    if (slots_.empty())
    {
        return std::nullopt;
    }
    std::size_t slot = slotOf(text);
    while (slots_[slot])
    {
        if (strings[*slots_[slot]] == text)
        {
            return slots_[slot];
        }
        slot = (slot + 1) % slots_.size();
    }
    return std::nullopt;
}

void
StringHashTable::
insert(
    StringIndex const id,
    std::string_view const text,
    StringList const& strings)
{
    // Keep the table at most three quarters full
    if ((strings.size() + 1) * 4 > slots_.size() * 3)
    {
        grow(strings);
    }
    std::size_t slot = slotOf(text);
    while (slots_[slot])
    {
        slot = (slot + 1) % slots_.size();
    }
    slots_[slot] = id;
}

void
StringHashTable::
grow(StringList const& strings)
{
    std::size_t const count = slots_.empty() ? 8 : slots_.size() * 2;
    std::vector<Optional<StringIndex>> grown(count);
    for (Optional<StringIndex> const id: slots_)
    {
        if (!id)
        {
            continue;
        }
        std::size_t slot = hashOf(strings[*id]) % count;
        while (grown[slot])
        {
            slot = (slot + 1) % count;
        }
        grown[slot] = id;
    }
    slots_.swap(grown);
}

StringIndex
StringPool::
insert(std::string_view const text)
{
    if (Optional<StringIndex> const found = find(text))
    {
        return *found;
    }
    StringIndex const id{static_cast<std::uint32_t>(strings_.size())};
    // Build the string before the vector can grow, so `text` may be a view
    // into the pool
    strings_.push_back(std::string(text));
    ids_.insert(id, strings_[id], strings_);
    return id;
}

Optional<StringIndex>
StringPool::
find(std::string_view const text) const
{
    return ids_.find(text, strings_);
}

} // mrdocs::detail::tagfile
