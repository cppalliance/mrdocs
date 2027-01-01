//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "NamespacesFinalizer.hpp"
#include "detail/areAliasesOfSame.hpp"
#include "detail/forEachNested.hpp"
#include "detail/isAmbiguousWithInlineMember.hpp"
#include <mrdocs/ADT/Overload.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Describe/ForEach.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <llvm/ADT/SmallVector.h>
#include <algorithm>
#include <iterator>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace mrdocs {

NamespacesFinalizer::FinalizerResult
NamespacesFinalizer::
operator()(NamespaceSymbol const& namespaceSymbol)
{
    reporter_.trace(
        "Finalizing namespace '{}'",
        corpus_.Corpus::qualifiedName(namespaceSymbol));

    // 1) Finalize sub-namespaces
    SymbolID const id = namespaceSymbol.id;
    std::vector<SymbolID> const subNamespaceIds =
        namespaceSymbol.Members.Namespaces;
    llvm::SmallVector<SymbolID, 64> removedNamespaces;
    std::vector<SymbolID> inlineNamespaces;
    for (Symbol const& info: corpus_.find(subNamespaceIds))
    {
        MRDOCS_ASSERT(info.isNamespace());
        SymbolID memberID = info.id;
        auto const& member = info.asNamespace();
        bool const isMoved = member.IsInline &&
            config_.inlineNamespaceMembers ==
                ConfigSchema::InlineNamespaceMembers::Move;
        if (auto const res = (*this)(member);
            res == FinalizerResult::Removed)
        {
            removedNamespaces.push_back(memberID);
        }
        else if (isMoved)
        {
            inlineNamespaces.push_back(memberID);
        }
    }
    if (!removedNamespaces.empty())
    {
        corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
            for (SymbolID const& memberID : removedNamespaces)
            {
                auto it = std::ranges::find(N.Members.Namespaces, memberID);
                MRDOCS_ASSERT(it != N.Members.Namespaces.end());
                N.Members.Namespaces.erase(it);
            }
        });
    }
    if (!inlineNamespaces.empty())
    {
        moveInlineMembers(id, inlineNamespaces);
    }
    NamespaceSymbol const& I = *corpus_.get<NamespaceSymbol>(id);

    // No more steps for the global namespace
    MRDOCS_CHECK_OR(I.id != SymbolID::global, FinalizerResult::None);

    // No more steps for documented namespaces
    MRDOCS_CHECK_OR(!I.doc, FinalizerResult::None);

    // 2) Remove empty undocumented namespaces
    auto memberIds = allMembers(I);
    if (std::ranges::empty(memberIds))
    {
        if (!config_.extractEmptyNamespaces)
        {
            corpus_.extract(id);
            return FinalizerResult::Removed;
        }
        return FinalizerResult::None;
    }

    // 3) If the namespace is regular and undocumented,
    // it's extraction mode is updated according to
    // its members
    MRDOCS_CHECK_OR(I.Extraction == ExtractionMode::Regular, FinalizerResult::None);
    auto members = corpus_.find(memberIds);
    bool allDependencies = true;
    bool allImplementationDefined = true;
    bool anySeeBelow = false;
    for (Symbol const& member : members)
    {
        if (member.Extraction == ExtractionMode::Regular)
        {
            // It has a regular member, so it should remain
            // regular
            return FinalizerResult::None;
        }
        if (member.Extraction != ExtractionMode::Dependency)
        {
            allDependencies = false;
        }
        if (member.Extraction != ExtractionMode::ImplementationDefined)
        {
            allImplementationDefined = false;
        }
        if (member.Extraction == ExtractionMode::SeeBelow)
        {
            anySeeBelow = true;
        }
    }

    ExtractionMode extraction = I.Extraction;
    if (allDependencies)
    {
        extraction = ExtractionMode::Dependency;
    }
    else if (allImplementationDefined)
    {
        extraction = ExtractionMode::ImplementationDefined;
    }
    else if (anySeeBelow)
    {
        extraction = ExtractionMode::SeeBelow;
    }
    corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
        N.Extraction = extraction;
    });
    return FinalizerResult::Changed;
}

void
NamespacesFinalizer::
moveInlineMembers(
    SymbolID const& id, std::span<SymbolID const> const inlineNamespaces)
{
    // Every member that lookup finds in the namespace, by name
    struct Member
    {
        SymbolID id;
        SymbolID scope;
    };
    std::unordered_map<std::string, std::vector<Member>> named;
    auto const addMembers = [&](SymbolID const& scope)
    {
        for (SymbolID const& memberId :
            allMembers(*corpus_.get<NamespaceSymbol>(scope)))
        {
            Optional<Symbol const&> member = corpus_.get(memberId);
            MRDOCS_CHECK_OR_CONTINUE(member);
            MRDOCS_CHECK_OR_CONTINUE(!member->Name.empty());
            // A program finds a hidden friend only through its class
            MRDOCS_CHECK_OR_CONTINUE(
                !member->isFunction() ||
                !member->asFunction().HiddenFriendOf);
            named[member->Name].push_back({memberId, scope});
        }
    };
    addMembers(id);
    for (SymbolID const& inlineId : inlineNamespaces)
    {
        addMembers(inlineId);
    }

    // The conflicts are all found before a symbol is removed, since two
    // inline namespaces can conflict with each other
    std::vector<std::pair<SymbolID, SymbolID>> conflicts;
    std::vector<std::pair<SymbolID, SymbolID>> repeatedAliases;
    for (auto const& [name, members] : named)
    {
        for (Member const& a : members)
        {
            MRDOCS_CHECK_OR_CONTINUE(a.scope != id);
            auto const other = std::ranges::find_if(
                members, [&](Member const& b)
            {
                return a.scope != b.scope &&
                    detail::isAmbiguousWithInlineMember(
                        corpus_, *corpus_.get(a.id), *corpus_.get(b.id));
            });
            if (other != members.end())
            {
                conflicts.emplace_back(a.id, other->id);
                continue;
            }
            // The members of the namespace come first, so its alias stays
            auto const kept = std::ranges::find_if(
                members, [&](Member const& b)
            {
                return a.id == b.id || detail::areAliasesOfSame(
                    corpus_, *corpus_.get(a.id), *corpus_.get(b.id));
            });
            if (kept->id != a.id)
            {
                repeatedAliases.emplace_back(a.id, kept->id);
            }
        }
    }
    std::ranges::sort(conflicts);
    for (auto const& [memberId, otherId] : conflicts)
    {
        Symbol const& member = *corpus_.get(memberId);
        MRDOCS_CHECK_OR_CONTINUE(
            member.Extraction != ExtractionMode::Dependency);
        auto const loc = getPrimaryLocation(member);
        reporter_.warn(
            "{}:{}:{}: '{}' is not documented: it conflicts with '{}'",
            loc ? loc->SourcePath : "<unknown>",
            loc ? loc->LineNumber : 0,
            loc ? loc->ColumnNumber : 0,
            corpus_.Corpus::qualifiedName(
                member, {.templateArguments = true}),
            corpus_.Corpus::qualifiedName(
                *corpus_.get(otherId), {.templateArguments = true}));
    }
    std::unordered_set<SymbolID> removed;
    for (auto const& [memberId, otherId] : conflicts)
    {
        extractWithMembers(memberId, removed);
    }
    for (auto const& [aliasId, keptId] : repeatedAliases)
    {
        Optional<Symbol const&> const kept = corpus_.get(keptId);
        MRDOCS_CHECK_OR_CONTINUE(kept && corpus_.exists(aliasId));
        if (!kept->doc)
        {
            corpus_.modify(keptId, [&](Symbol& kept) {
                kept.doc = corpus_.get(aliasId)->doc;
            });
        }
        extractWithMembers(aliasId, removed);
        keptAliases_.emplace(aliasId, keptId);
    }

    static constexpr auto lists =
        describe::memberPointers<NamespaceTranche>();
    for (SymbolID const& inlineId : inlineNamespaces)
    {
        NamespaceTranche members =
            corpus_.get<NamespaceSymbol>(inlineId)->Members;
        corpus_.extract(inlineId);
        for (auto const list : lists)
        {
            std::erase_if(members.*list, [&](SymbolID const& memberId) {
                return removed.contains(memberId);
            });
        }
        for (SymbolID const& memberId : allMembers(members))
        {
            corpus_.modify(memberId, [&](Symbol& member) {
                member.Parent = id;
            });
        }
        corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
            for (auto const list : lists)
            {
                std::ranges::copy(
                    members.*list, std::back_inserter(N.Members.*list));
            }
            std::erase(N.Members.Namespaces, inlineId);
        });
    }
}

void
NamespacesFinalizer::
renameRepeatedAliases()
{
    MRDOCS_CHECK_OR(!keptAliases_.empty());
    std::vector<SymbolID> users;
    for (Symbol const& symbol : corpus_)
    {
        bool isUser = false;
        visit(symbol, [&](auto const& object)
        {
            // The finalizer of the documentation comments finds its IDs later
            detail::forEachNested<SymbolID, DocComment>(object, Overload{
                [&](SymbolID const& id)
                {
                    isUser = isUser || keptAliases_.contains(id);
                },
                [](DocComment const&) {}});
        });
        if (isUser)
        {
            users.push_back(symbol.id);
        }
    }
    for (SymbolID const& user : users)
    {
        corpus_.modify(user, [&](Symbol& symbol)
        {
            visit(symbol, [&](auto& object)
            {
                detail::forEachNested<SymbolID, DocComment>(object, Overload{
                    [&](SymbolID& id)
                    {
                        // An alias of nested inline namespaces moves twice
                        for (auto it = keptAliases_.find(id);
                             it != keptAliases_.end();
                             it = keptAliases_.find(id))
                        {
                            id = it->second;
                        }
                    },
                    [](DocComment const&) {}});
            });
        });
    }
}

void
NamespacesFinalizer::
extractWithMembers(
    SymbolID const& id, std::unordered_set<SymbolID>& removed)
{
    Optional<Symbol const&> symbol = corpus_.get(id);
    MRDOCS_CHECK_OR(symbol);
    std::vector<SymbolID> members;
    visit(*symbol, [&]<class T>(T const& I)
    {
        if constexpr (SymbolParent<T>)
        {
            // With `using o::f` in a removed class, the function `o::f` stays.
            // It is a member of the using-declaration, and its parent is `o`.
            constexpr Corpus::VisitMembersOptions own{.skipInherited = true};
            corpus_.visitMembers<own>(I, [&](Symbol const& member)
            {
                members.push_back(member.id);
            });
        }
        if constexpr (T::isRecord())
        {
            // A program finds a hidden friend only through its class
            for (FriendInfo const& befriended : I.Friends)
            {
                Optional<FunctionSymbol const&> const function =
                    corpus_.get<FunctionSymbol>(befriended.id);
                if (function && function->HiddenFriendOf == id)
                {
                    members.push_back(befriended.id);
                }
            }
        }
    });
    for (SymbolID const& member : members)
    {
        extractWithMembers(member, removed);
    }
    removed.insert(id);
    corpus_.extract(id);
}

} // mrdocs
