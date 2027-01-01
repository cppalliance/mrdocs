//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/detail/Corpus/NameIndex/ScopeMembers.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <algorithm>
#include <concepts>
#include <cstdint>
#include <vector>

namespace mrdocs::detail {

namespace {

// The bit of the place of a member extracted as a dependency or as
// implementation-defined, so the regular and see-below members come first in
// every bucket
constexpr std::uint64_t listedLaterBit = std::uint64_t{1} << 63;

// The bit of the place of a member declared in another scope, such as a
// member of an inline namespace that the corpus copied here, so the members
// that the scope declares come first
constexpr std::uint64_t declaredElsewhereBit = std::uint64_t{1} << 62;

/*  Return the entry of a member in a bucket of a scope.
*/
ScopeMembers::Entry
bucketEntry(
    SymbolID const& scope, Symbol const& member, std::uint64_t const place)
{
    std::uint64_t order = place;
    if (!mightGenerate(member))
    {
        order |= listedLaterBit;
    }
    if (member.Parent != scope)
    {
        order |= declaredElsewhereBit;
    }
    return {order, &member};
}

/*  Insert an entry into a bucket at its sorted place, unless the bucket holds it. */
void
insertEntry(
    std::vector<ScopeMembers::Entry>& bucket,
    ScopeMembers::Entry const& entry)
{
    auto const at = std::ranges::lower_bound(
        bucket, entry.order, {}, &ScopeMembers::Entry::order);
    if (at == bucket.end() || *at != entry)
    {
        bucket.insert(at, entry);
    }
}

/*  Erase an entry from a bucket and tell whether the bucket held it. */
bool
eraseEntry(
    std::vector<ScopeMembers::Entry>& bucket,
    ScopeMembers::Entry const& entry)
{
    auto const at = std::ranges::lower_bound(
        bucket, entry.order, {}, &ScopeMembers::Entry::order);
    if (at == bucket.end() || *at != entry)
    {
        return false;
    }
    bucket.erase(at);
    return true;
}

/*  Return whether a member is a conversion function or an overload set of them. */
bool
isConversion(Symbol const& member)
{
    return visit(member, []<typename MInfoTy>(MInfoTy const& M)
    {
        if constexpr (
            std::same_as<MInfoTy, FunctionSymbol> ||
            std::same_as<MInfoTy, OverloadsSymbol>)
        {
            return M.FuncClass == FunctionClass::Conversion;
        }
        return false;
    });
}

} // (anon)

std::uint64_t
ScopeMembers::
place(
    Group const group,
    std::uint32_t const position,
    std::uint32_t const inSet) noexcept
{
    // The group in bits 60 and 61, the position among the direct members
    // in bits 31 to 59, and the position in the overload set below
    return (static_cast<std::uint64_t>(group) << 60) |
        (static_cast<std::uint64_t>(position & 0x1FFFFFFF) << 31) |
        (inSet & 0x7FFFFFFF);
}

void
ScopeMembers::
insert(
    SymbolID const& scope, Symbol const& member, std::uint64_t const place)
{
    Entry const entry = bucketEntry(scope, member, place);
    insertEntry(byName[member.Name], entry);
    if (isConversion(member))
    {
        insertEntry(conversions, entry);
    }
    if (isTransparent(member))
    {
        insertEntry(transparent, Entry{place, &member});
    }
}

void
ScopeMembers::
erase(
    SymbolID const& scope, Symbol const& member, std::uint64_t const place)
{
    Entry const entry = bucketEntry(scope, member, place);
    auto const named = byName.find(member.Name);
    // Every bucket holds the member when its bucket of names does
    if (named == byName.end() || !eraseEntry(named->second, entry))
    {
        return;
    }
    if (named->second.empty())
    {
        byName.erase(named);
    }
    if (isConversion(member))
    {
        eraseEntry(conversions, entry);
    }
    if (isTransparent(member))
    {
        eraseEntry(transparent, Entry{place, &member});
    }
}

std::span<ScopeMembers::Entry const>
ScopeMembers::candidates(ParsedRefComponent const& component) const
{
    if (component.isConversion())
    {
        return conversions;
    }
    auto const it = byName.find(component.Name);
    return it == byName.end()
        ? std::span<Entry const>()
        : std::span<Entry const>(it->second);
}

void
ScopeMembers::
shrink_to_fit()
{
    byName.rehash(0);
    for (auto& [name, bucket]: byName)
    {
        bucket.shrink_to_fit();
    }
    conversions.shrink_to_fit();
    transparent.shrink_to_fit();
}

void
MemberScopes::
insert(Entry const& entry)
{
    auto const at = std::ranges::lower_bound(entries, entry);
    if (at == entries.end() || *at != entry)
    {
        entries.insert(at, entry);
    }
}

void
MemberScopes::
erase(Entry const& entry)
{
    std::erase(entries, entry);
}

bool
MemberScopes::
empty() const noexcept
{
    return entries.empty();
}

void
MemberScopes::
shrink_to_fit()
{
    entries.shrink_to_fit();
}

} // mrdocs::detail
