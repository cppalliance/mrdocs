//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "OverloadsFinalizer.hpp"
#include <mrdocs/Metadata/Attributes.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <algorithm>
#include <cstddef>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/SmallVector.h>

namespace mrdocs {

namespace {
// A copy of an attribute carrying only its kind and normalized name, with the
// evaluated properties reset to their defaults. Used when the overloads share
// an attribute kind but disagree on its property values.
Polymorphic<Attribute>
bareAttribute(Attribute const& attr)
{
    return visit(attr, [](auto const& concrete) -> Polymorphic<Attribute>
    {
        using T = std::remove_cvref_t<decltype(concrete)>;
        T fresh{};
        fresh.Name = concrete.Name;
        return Polymorphic<Attribute>(std::move(fresh));
    });
}

// The attributes shared by every overload in a set. An attribute kind is placed
// on the set only when every member carries it; the merged attribute keeps a
// property value only when all members agree on it, otherwise the kind is kept
// with default properties. This gives the overload set its own attributes
// instead of borrowing the first overload's.
std::vector<Polymorphic<Attribute>>
mergeSharedAttributes(Corpus const& corpus, std::vector<SymbolID> const& memberIds)
{
    std::vector<Polymorphic<Attribute>> merged;
    MRDOCS_CHECK_OR(!memberIds.empty(), merged);

    // Resolve every member. If any is unresolved we cannot prove an attribute
    // is shared by all of them, so nothing is merged.
    std::vector<Symbol const*> members;
    members.reserve(memberIds.size());
    for (SymbolID const& id: memberIds)
    {
        Optional<Symbol const&> m = corpus.get(id);
        MRDOCS_CHECK_OR(m, {});
        members.push_back(&*m);
    }

    // A kind shared by all members must appear on the first member, so the
    // first member's attributes are the only merge candidates.
    for (Polymorphic<Attribute> const& candidate: members.front()->Attributes)
    {
        AttributeKind const kind = candidate->Kind;
        bool const alreadyMerged = std::ranges::any_of(merged,
            [kind](Polymorphic<Attribute> const& a){ return a->Kind == kind; });
        MRDOCS_CHECK_OR_CONTINUE(!alreadyMerged);

        auto attrOfKind = [kind](Symbol const* m) -> Polymorphic<Attribute> const*
        {
            for (Polymorphic<Attribute> const& a: m->Attributes)
            {
                if (a->Kind == kind)
                {
                    return &a;
                }
            }
            return nullptr;
        };

        // Every member must carry this kind; note whether they are identical.
        bool sharedByAll = true;
        bool identical = true;
        for (Symbol const* m: members)
        {
            Polymorphic<Attribute> const* a = attrOfKind(m);
            if (!a)
            {
                sharedByAll = false;
                break;
            }
            if (*a != candidate)
            {
                identical = false;
            }
        }
        MRDOCS_CHECK_OR_CONTINUE(sharedByAll);

        merged.push_back(identical ? candidate : bareAttribute(*candidate));
    }
    return merged;
}

SymbolID
findBaseClassPermutation(
    SymbolID const& contextId,
    Corpus const& corpus,
    llvm::ArrayRef<SymbolID> sameNameFunctionIds)
{
    // Find the RecordSymbol
    Optional<Symbol const&> info = corpus.get(contextId);
    MRDOCS_CHECK_OR(info, SymbolID::invalid);
    MRDOCS_CHECK_OR(info->isRecord(), SymbolID::invalid);
    for (auto const& base: info->asRecordPtr()->Bases)
    {
        // Find the i-th base class
        MRDOCS_CHECK_OR(base.Type, SymbolID::invalid);
        auto const baseInfo = corpus.get(base.Type->namedSymbol());
        MRDOCS_CHECK_OR_CONTINUE(baseInfo);
        auto const baseRecord = baseInfo->asRecordPtr();
        MRDOCS_CHECK_OR_CONTINUE(baseRecord);

        // Iterate over all function tranches
        RecordTranche const* tranchesPtrs[] = {
            &baseRecord->Interface.Public,
            &baseRecord->Interface.Protected,
            &baseRecord->Interface.Private,
        };
        for (RecordTranche const* tranchePtr: tranchesPtrs)
        {
            std::vector<SymbolID> const* trancheFunctionPtrs[] = {
                &tranchePtr->Functions,
                &tranchePtr->StaticFunctions
            };
            for (std::vector<SymbolID> const* trancheFunctionsPtr:
                 trancheFunctionPtrs)
            {
                // Find an overload set that's a permutation of the same
                // name functions
                for (SymbolID const& baseID: *trancheFunctionsPtr)
                {
                    Optional<Symbol const&> baseFuncMember = corpus.get(baseID);
                    MRDOCS_CHECK_OR_CONTINUE(baseFuncMember);
                    MRDOCS_CHECK_OR_CONTINUE(baseFuncMember->isOverloads());
                    auto const* overloads = baseFuncMember->asOverloadsPtr();
                    MRDOCS_CHECK_OR_CONTINUE(overloads);
                    // Does this overload set have the same functions
                    MRDOCS_CHECK_OR_CONTINUE(
                        std::ranges::is_permutation(
                            overloads->Members,
                            sameNameFunctionIds));
                    return overloads->id;
                }
            }
        }
    }
    return SymbolID::invalid;
}

SymbolID
findIntroducedNamespacePermutation(
    SymbolID const& contextId,
    Corpus const& corpus,
    llvm::ArrayRef<SymbolID> sameNameFunctionIds)
{
    // Find the UsingSymbol
    Optional<Symbol const&> info = corpus.get(contextId);
    MRDOCS_CHECK_OR(info, SymbolID::invalid);
    MRDOCS_CHECK_OR(info->isUsing(), SymbolID::invalid);

    // Find the FunctionSymbol for the first shadow declaration
    MRDOCS_CHECK_OR(!sameNameFunctionIds.empty(), SymbolID::invalid);
    Optional<Symbol const&> firstShadowInfo = corpus.get(sameNameFunctionIds.front());
    MRDOCS_CHECK_OR(firstShadowInfo, SymbolID::invalid);
    MRDOCS_CHECK_OR(firstShadowInfo->isFunction(), SymbolID::invalid);
    auto const* firstShadowFunction = firstShadowInfo->asFunctionPtr();

    // Find the introduced namespace of the first shadow declaration
    MRDOCS_CHECK_OR(firstShadowFunction->Parent, SymbolID::invalid);
    Optional<Symbol const&> parentInfo = corpus.get(firstShadowFunction->Parent);
    MRDOCS_CHECK_OR(parentInfo, SymbolID::invalid);
    MRDOCS_CHECK_OR(parentInfo->isNamespace(), SymbolID::invalid);
    auto const* parentNamespace = parentInfo->asNamespacePtr();

    // Find an overload set that's a permutation of the same name functions
    for (SymbolID const& baseID: parentNamespace->Members.Functions)
    {
        Optional<Symbol const&> baseFuncMember = corpus.get(baseID);
        MRDOCS_CHECK_OR_CONTINUE(baseFuncMember);
        MRDOCS_CHECK_OR_CONTINUE(baseFuncMember->isOverloads());
        auto const* overloads = baseFuncMember->asOverloadsPtr();
        MRDOCS_CHECK_OR_CONTINUE(overloads);
        // Does this overload set have the same functions
        MRDOCS_CHECK_OR_CONTINUE(
            std::ranges::is_permutation(
                overloads->Members,
                sameNameFunctionIds));
        return overloads->id;
    }
    return SymbolID::invalid;
}
}

void
OverloadsFinalizer::
foldOverloads(SymbolID const& contextId, std::vector<SymbolID>& functionIds, bool isStatic)
{
    Optional<Symbol const&> contextInfo = corpus_.get(contextId);
    MRDOCS_CHECK_OR(contextInfo);

    // A sorted list has its overloads side by side, so a list with no equal
    // neighbors has nothing to fold
    auto const nameOf = [&](SymbolID const& id) -> std::string_view
    {
        Optional<Symbol const&> symbol = corpus_.get(id);
        return symbol ? std::string_view(symbol->Name) : std::string_view();
    };
    if (std::ranges::is_sorted(functionIds, {}, nameOf) &&
        std::ranges::adjacent_find(functionIds, {}, nameOf) ==
            functionIds.end())
    {
        return;
    }

    // Most functions have a name of their own. Counting the names first skips
    // them without a search through all the functions of the namespace
    std::unordered_map<std::string, std::size_t> nameCounts;
    for (SymbolID const& id : functionIds)
    {
        Optional<Symbol const&> symbol = corpus_.get(id);
        MRDOCS_CHECK_OR_CONTINUE(symbol);
        ++nameCounts[symbol->Name];
    }

    for (auto functionIdIt = functionIds.begin();
         functionIdIt != functionIds.end();
         ++functionIdIt)
    {
        // Get the FunctionSymbol for the current id
        auto infoPtr = corpus_.get(*functionIdIt);
        MRDOCS_CHECK_OR_CONTINUE(infoPtr);
        auto const* function = infoPtr->asFunctionPtr();
        MRDOCS_CHECK_OR_CONTINUE(function);
        MRDOCS_CHECK_OR_CONTINUE(nameCounts[function->Name] > 1);

        // Check if the FunctionSymbol is unique
        std::ranges::subrange otherFunctionIds(
            std::next(functionIdIt),
            functionIds.end());
        auto isSameNameFunction = [&](SymbolID const& otherID) {
            auto const otherFunctionPtr = corpus_.get(otherID);
            MRDOCS_CHECK_OR(otherFunctionPtr, false);
            Symbol const& otherInfo = *otherFunctionPtr;
            return function->Name == otherInfo.Name;
        };
        auto sameNameIt = std::ranges::
            find_if(otherFunctionIds, isSameNameFunction);
        bool const isUniqueFunction = sameNameIt == otherFunctionIds.end();
        MRDOCS_CHECK_OR_CONTINUE(!isUniqueFunction);

        // Create a list of FunctionSymbol overloads
        auto sameNameFunctionIdsView =
            std::ranges::subrange(functionIdIt, functionIds.end()) |
            std::views::filter(isSameNameFunction);
        llvm::SmallVector<SymbolID, 16> sameNameFunctionIds(
            sameNameFunctionIdsView.begin(),
            sameNameFunctionIdsView.end());

        // Check if any of the base classes has an overload set
        // with the exact same function ids. If that's the case,
        // the function will create a reference.
        if (contextInfo->isRecord())
        {
            SymbolID equivalentOverloadsID = findBaseClassPermutation(
                contextId,
                corpus_,
                sameNameFunctionIds);
            if (equivalentOverloadsID)
            {
                MRDOCS_ASSERT(corpus_.exists(equivalentOverloadsID));
                // This base overload set becomes the
                // representation in the record
                *functionIdIt = equivalentOverloadsID;
                auto const offset = functionIdIt - functionIds.begin();
                // Erase the other function ids with
                // the same name
                for (SymbolID sameNameId: sameNameFunctionIds)
                {
                    std::erase(functionIds, sameNameId);
                }
                functionIdIt = functionIds.begin() + offset;
                continue;
            }
        }

        // Check if the namespace of the name introduced in the
        // using declaration has an overload set with the
        // exact same function ids. If that's the case,
        // the function will create a reference.
        if (contextInfo->isUsing())
        {
            SymbolID introducedOverloadsID = findIntroducedNamespacePermutation(
                contextId,
                corpus_,
                sameNameFunctionIds);
            if (introducedOverloadsID)
            {
                MRDOCS_ASSERT(corpus_.exists(introducedOverloadsID));
                // This base overload set becomes the
                // representation in the record
                *functionIdIt = introducedOverloadsID;
                auto const offset = functionIdIt - functionIds.begin();
                // Erase the other function ids with
                // the same name
                for (SymbolID sameNameId: sameNameFunctionIds)
                {
                    std::erase(functionIds, sameNameId);
                }
                functionIdIt = functionIds.begin() + offset;
                continue;
            }
        }

        // FunctionSymbol is not unique and there's no equivalent
        // overload set in base classes, so we merge it with the
        // other FunctionSymbols into a new OverloadsSymbol
        OverloadsSymbol O(contextId, function->Name, function->Access, isStatic);
        addMember(O, *function);
        *functionIdIt = O.id;
        auto const itOffset = functionIdIt - functionIds.begin();
        for (auto otherIt = functionIdIt + 1; otherIt != functionIds.end(); ++otherIt)
        {
            Optional<Symbol const&> otherInfoPtr = corpus_.get(*otherIt);
            MRDOCS_CHECK_OR_CONTINUE(otherInfoPtr);
            auto const* otherFunction = otherInfoPtr->asFunctionPtr();
            MRDOCS_CHECK_OR_CONTINUE(otherFunction);
            if (function->Name == otherFunction->Name)
            {
                addMember(O, *otherFunction);
                otherIt = std::prev(functionIds.erase(otherIt));
            }
        }
        functionIdIt = functionIds.begin() + itOffset;

        // Give the overload set the attributes shared by all its overloads.
        O.Attributes = mergeSharedAttributes(corpus_, O.Members);

        [[maybe_unused]] bool const inserted = corpus_.insert(std::move(O));
        MRDOCS_ASSERT(inserted);
    }
}

namespace {
template <class T>
constexpr
auto
toDerivedView(std::vector<SymbolID> const& ids, Corpus const& c)
{
    return ids |
        std::views::transform([&c](SymbolID const& id) {
            return c.get<T>(id);
        }) |
        std::views::filter([](Optional<T const&> const& symbol) {
            return symbol.has_value();
        }) |
        std::views::transform([](Optional<T const&> const& symbol) -> T const& {
            return *symbol;
        });
}
}

void
OverloadsFinalizer::
operator()(NamespaceSymbol const& namespaceSymbol)
{
    SymbolID const id = namespaceSymbol.id;
    MRDOCS_CHECK_OR(!finalized_.contains(id));
    finalized_.emplace(id);

    // The functions are folded in a copy, since folding reads the corpus
    // for the namespace, and the copy then replaces the list
    std::vector<SymbolID> functions = namespaceSymbol.Members.Functions;
    foldOverloads(id, functions, true);
    corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
        N.Members.Functions = std::move(functions);
    });

    NamespaceSymbol const& I = *corpus_.get<NamespaceSymbol>(id);
    for (RecordSymbol const& RI: toDerivedView<RecordSymbol>(I.Members.Records, corpus_))
    {
        operator()(RI);
    }
    for (NamespaceSymbol const& NI: toDerivedView<NamespaceSymbol>(I.Members.Namespaces, corpus_))
    {
        operator()(NI);
    }
    for (UsingSymbol const& UI: toDerivedView<UsingSymbol>(I.Members.Usings, corpus_))
    {
        operator()(UI);
    }
}

void
OverloadsFinalizer::
operator()(RecordSymbol const& recordSymbol)
{
    SymbolID const id = recordSymbol.id;
    MRDOCS_CHECK_OR(!finalized_.contains(id));
    finalized_.emplace(id);

    for (auto const& b: recordSymbol.Bases)
    {
        auto const& BT = b.Type;
        MRDOCS_ASSERT(!BT.valueless_after_move());
        MRDOCS_CHECK_OR(BT->isNamed());
        auto const& NT = BT->asNamed();
        MRDOCS_CHECK_OR(NT.Name);
        auto const& NI = NT.Name->asName();
        MRDOCS_CHECK_OR(NI.id);
        Optional<RecordSymbol const&> baseRecord = corpus_.get<RecordSymbol>(NI.id);
        MRDOCS_CHECK_OR(baseRecord);
        operator()(*baseRecord);
    }

    // The functions are folded in a copy, since folding reads the corpus
    // for the record, and the copy then replaces the lists
    RecordInterface interface = corpus_.get<RecordSymbol>(id)->Interface;
    foldOverloads(id, interface.Public.Functions, false);
    foldOverloads(id, interface.Protected.Functions, false);
    foldOverloads(id, interface.Private.Functions, false);
    foldOverloads(id, interface.Public.StaticFunctions, true);
    foldOverloads(id, interface.Protected.StaticFunctions, true);
    foldOverloads(id, interface.Private.StaticFunctions, true);
    corpus_.modify<RecordSymbol>(id, [&](RecordSymbol& R) {
        R.Interface = std::move(interface);
    });

    RecordSymbol const& I = *corpus_.get<RecordSymbol>(id);
    for (RecordSymbol const& RI: toDerivedView<RecordSymbol>(I.Interface.Public.Records, corpus_)) {
        operator()(RI);
    }
    for (RecordSymbol const& RI: toDerivedView<RecordSymbol>(I.Interface.Protected.Records, corpus_)) {
        operator()(RI);
    }
    for (RecordSymbol const& RI: toDerivedView<RecordSymbol>(I.Interface.Private.Records, corpus_)) {
        operator()(RI);
    }
}

void
OverloadsFinalizer::
operator()(UsingSymbol const& usingSymbol)
{
    SymbolID const id = usingSymbol.id;
    MRDOCS_CHECK_OR(!finalized_.contains(id));
    finalized_.emplace(id);

    auto shadowFunctions = toDerivedView<FunctionSymbol>(usingSymbol.ShadowDeclarations, corpus_);
    for (FunctionSymbol const& FI: shadowFunctions)
    {
        Optional<Symbol const&> PI = corpus_.get(FI.Parent);
        MRDOCS_CHECK_OR_CONTINUE(PI);
        if (auto const* NI = PI->asNamespacePtr())
        {
            operator()(*NI);
        }
        else if (auto const* RI = PI->asRecordPtr())
        {
            operator()(*RI);
        }
        break;
    }

    // The shadows are folded in a copy, since folding reads the corpus for
    // the using declaration, and the copy then replaces the list
    std::vector<SymbolID> shadows =
        corpus_.get<UsingSymbol>(id)->ShadowDeclarations;
    foldOverloads(id, shadows, true);
    corpus_.modify<UsingSymbol>(id, [&](UsingSymbol& U) {
        U.ShadowDeclarations = std::move(shadows);
    });
}

} // mrdocs
