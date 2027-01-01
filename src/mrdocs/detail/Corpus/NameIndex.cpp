//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "Lookup.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/detail/Corpus/NameIndex.hpp>
#include <mrdocs/detail/Corpus/NameIndex/ScopeMembers.hpp>
#include <algorithm>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mrdocs::detail {

namespace {

/*  Call a function with the ID and the position of every member a symbol lists, in member order.

    The lists are not copied.
*/
template <class F>
void
forEachListed(Symbol const& symbol, F const& f)
{
    visit(symbol, [&]<typename InfoTy>(InfoTy const& info)
    {
        if constexpr (SymbolParent<InfoTy>)
        {
            std::uint32_t i = 0;
            for (SymbolID const& id: allMembers(info))
            {
                f(id, i++);
            }
        }
    });
}

/*  Remove an entry from the scopes of a member, and the member when no entry is left.
*/
void
eraseMemberScope(
    std::unordered_map<SymbolID, MemberScopes>& memberScopes,
    SymbolID const& member,
    MemberScopes::Entry const& entry)
{
    auto const it = memberScopes.find(member);
    if (it == memberScopes.end())
    {
        return;
    }
    it->second.erase(entry);
    if (it->second.empty())
    {
        memberScopes.erase(it);
    }
}

} // (anon)

void
NameIndex::
place(
    Symbol const& member,
    MemberScopes::Entry const& entry,
    bool const joins)
{
    auto const it = corpusScopeMembers_.find(entry.scope);
    if (it == corpusScopeMembers_.end())
    {
        return;
    }
    std::uint64_t const at = ScopeMembers::place(
        entry.group, entry.position, entry.inSet);
    if (joins)
    {
        it->second.insert(entry.scope, member, at);
    }
    else
    {
        it->second.erase(entry.scope, member, at);
    }
}

void
NameIndex::
listSet(
    Symbol const& set,
    MemberScopes::Entry const& setEntry,
    Corpus const& corpus,
    bool const lists)
{
    forEachListed(set, [&](SymbolID const& id, std::uint32_t const j)
    {
        MemberScopes::Entry const entry{setEntry.scope,
            ScopeMembers::Group::overloadFunction, setEntry.position, j};
        if (lists)
        {
            corpusMemberScopes_[id].insert(entry);
        }
        else
        {
            eraseMemberScope(corpusMemberScopes_, id, entry);
        }
        if (Optional<Symbol const&> const function = corpus.get(id))
        {
            place(*function, entry, lists);
        }
    });
}

void
NameIndex::
listScope(
    Symbol const& scope,
    Corpus const& corpus,
    bool const lists)
{
    if (lists)
    {
        corpusScopeMembers_[scope.id] = ScopeMembers();
    }
    else if (!corpusScopeMembers_.contains(scope.id))
    {
        return;
    }
    forEachListed(scope, [&](SymbolID const& id, std::uint32_t const i)
    {
        MemberScopes::Entry const entry{
            scope.id, ScopeMembers::Group::direct, i};
        if (lists)
        {
            corpusMemberScopes_[id].insert(entry);
        }
        else
        {
            eraseMemberScope(corpusMemberScopes_, id, entry);
        }
        Optional<Symbol const&> const member = corpus.get(id);
        if (!member)
        {
            return;
        }
        place(*member, entry, lists);
        if (member->isOverloads())
        {
            listSet(*member, entry, corpus, lists);
        }
    });
    if (!lists)
    {
        corpusScopeMembers_.erase(scope.id);
    }
}

void
NameIndex::
insert(Symbol const& symbol, Corpus const& corpus)
{
    if (isScope(symbol.Kind))
    {
        listScope(symbol, corpus, true);
    }
    // The tables of the scopes that list the symbol, and the functions of
    // an overload set in the scopes that list the set
    if (auto const it = corpusMemberScopes_.find(symbol.id);
        it != corpusMemberScopes_.end())
    {
        // Adding the functions of a set to the tables adds no entry of the
        // set itself, so these stay as they are while the loop reads them
        std::vector<MemberScopes::Entry> const& places = it->second.entries;
        for (MemberScopes::Entry const& entry: places)
        {
            place(symbol, entry, true);
            if (symbol.isOverloads() &&
                entry.group == ScopeMembers::Group::direct)
            {
                listSet(symbol, entry, corpus, true);
            }
        }
    }
}

void
NameIndex::
erase(Symbol const& symbol, Corpus const& corpus)
{
    // The entries of the symbol stay, since the scopes still list the
    // symbol, so a symbol inserted again goes back to them
    if (auto const it = corpusMemberScopes_.find(symbol.id);
        it != corpusMemberScopes_.end())
    {
        std::vector<MemberScopes::Entry> const& places = it->second.entries;
        for (MemberScopes::Entry const& entry: places)
        {
            place(symbol, entry, false);
            if (symbol.isOverloads() &&
                entry.group == ScopeMembers::Group::direct)
            {
                listSet(symbol, entry, corpus, false);
            }
        }
    }
    if (isScope(symbol.Kind))
    {
        listScope(symbol, corpus, false);
    }
}

Optional<ScopeMembers const&>
NameIndex::
scopeMembers(SymbolID const& id) const
{
    auto const it = corpusScopeMembers_.find(id);
    if (it == corpusScopeMembers_.end())
    {
        return std::nullopt;
    }
    return it->second;
}

std::span<MemberScopes::Entry const>
NameIndex::
scopesThatList(SymbolID const& member) const
{
    auto const it = corpusMemberScopes_.find(member);
    return it == corpusMemberScopes_.end()
        ? std::span<MemberScopes::Entry const>()
        : std::span<MemberScopes::Entry const>(it->second.entries);
}

Optional<std::uint64_t>
NameIndex::
placeIn(SymbolID const& scope, SymbolID const& member) const
{
    // The entries are sorted by scope and then by place
    std::span<MemberScopes::Entry const> const entries = scopesThatList(member);
    auto const first = std::ranges::lower_bound(
        entries, scope, {}, &MemberScopes::Entry::scope);
    if (first == entries.end() || first->scope != scope)
    {
        return std::nullopt;
    }
    return ScopeMembers::place(first->group, first->position, first->inSet);
}

void
NameIndex::
shrink_to_fit()
{
    corpusScopeMembers_.rehash(0);
    for (auto& [id, members]: corpusScopeMembers_)
    {
        members.shrink_to_fit();
    }
    corpusMemberScopes_.rehash(0);
    for (auto& [id, scopes]: corpusMemberScopes_)
    {
        scopes.shrink_to_fit();
    }
}

} // mrdocs::detail
