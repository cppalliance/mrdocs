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
#include <mrdocs/Support/Reflection/Describe.hpp>
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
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
mergeSharedAttributes(Corpus& corpus, std::vector<SymbolID> const& memberIds)
{
    std::vector<Polymorphic<Attribute>> merged;
    MRDOCS_CHECK_OR(!memberIds.empty(), merged);

    // Resolve every member. If any is unresolved we cannot prove an attribute
    // is shared by all of them, so nothing is merged.
    std::vector<Symbol const*> members;
    members.reserve(memberIds.size());
    for (SymbolID const& id: memberIds)
    {
        Symbol const* m = corpus.find(id);
        MRDOCS_CHECK_OR(m, {});
        members.push_back(m);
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
    Corpus& corpus,
    llvm::ArrayRef<SymbolID> sameNameFunctionIds)
{
    // Find the RecordSymbol
    Symbol* info = corpus.find(contextId);
    MRDOCS_CHECK_OR(info, SymbolID::invalid);
    MRDOCS_CHECK_OR(info->isRecord(), SymbolID::invalid);
    for (auto const& base: info->asRecordPtr()->Bases)
    {
        // Find the i-th base class
        MRDOCS_CHECK_OR(base.Type, SymbolID::invalid);
        auto const baseInfo = corpus.find(base.Type->namedSymbol());
        MRDOCS_CHECK_OR_CONTINUE(baseInfo);
        auto const baseRecord = baseInfo->asRecordPtr();
        MRDOCS_CHECK_OR_CONTINUE(baseRecord);

        // Iterate over all function tranches
        RecordTranche* tranchesPtrs[] = {
            &baseRecord->Interface.Public,
            &baseRecord->Interface.Protected,
            &baseRecord->Interface.Private,
        };
        for (RecordTranche* tranchePtr: tranchesPtrs)
        {
            std::vector<SymbolID>* trancheFunctionPtrs[] = {
                &tranchePtr->Functions,
                &tranchePtr->StaticFunctions
            };
            for (std::vector<SymbolID>* trancheFunctionsPtr:
                 trancheFunctionPtrs)
            {
                // Find an overload set that's a permutation of the same
                // name functions
                for (SymbolID const& baseID: *trancheFunctionsPtr)
                {
                    Symbol* baseFuncMember = corpus.find(baseID);
                    MRDOCS_CHECK_OR_CONTINUE(baseFuncMember);
                    MRDOCS_CHECK_OR_CONTINUE(baseFuncMember->isOverloads());
                    auto* overloads = baseFuncMember->asOverloadsPtr();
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
    Corpus& corpus,
    llvm::ArrayRef<SymbolID> sameNameFunctionIds)
{
    // Find the UsingSymbol
    Symbol* info = corpus.find(contextId);
    MRDOCS_CHECK_OR(info, SymbolID::invalid);
    MRDOCS_CHECK_OR(info->isUsing(), SymbolID::invalid);

    // Find the FunctionSymbol for the first shadow declaration
    MRDOCS_CHECK_OR(!sameNameFunctionIds.empty(), SymbolID::invalid);
    Symbol* firstShadowInfo = corpus.find(sameNameFunctionIds.front());
    MRDOCS_CHECK_OR(firstShadowInfo, SymbolID::invalid);
    MRDOCS_CHECK_OR(firstShadowInfo->isFunction(), SymbolID::invalid);
    auto* firstShadowFunction = firstShadowInfo->asFunctionPtr();

    // Find the introduced namespace of the first shadow declaration
    MRDOCS_CHECK_OR(firstShadowFunction->Parent, SymbolID::invalid);
    Symbol* parentInfo = corpus.find(firstShadowFunction->Parent);
    MRDOCS_CHECK_OR(parentInfo, SymbolID::invalid);
    MRDOCS_CHECK_OR(parentInfo->isNamespace(), SymbolID::invalid);
    auto* parentNamespace = parentInfo->asNamespacePtr();

    // Find an overload set that's a permutation of the same name functions
    for (SymbolID const& baseID: parentNamespace->Members.Functions)
    {
        Symbol* baseFuncMember = corpus.find(baseID);
        MRDOCS_CHECK_OR_CONTINUE(baseFuncMember);
        MRDOCS_CHECK_OR_CONTINUE(baseFuncMember->isOverloads());
        auto* overloads = baseFuncMember->asOverloadsPtr();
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
    Symbol* contextInfo = corpus_.find(contextId);
    MRDOCS_CHECK_OR(contextInfo);

    // A sorted list has its overloads side by side, so a list with no equal
    // neighbors has nothing to fold
    auto const nameOf = [&](SymbolID const& id) -> std::string_view
    {
        Symbol const* const symbol = corpus_.find(id);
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
        Symbol const* const symbol = corpus_.find(id);
        MRDOCS_CHECK_OR_CONTINUE(symbol);
        ++nameCounts[symbol->Name];
    }

    for (auto functionIdIt = functionIds.begin();
         functionIdIt != functionIds.end();
         ++functionIdIt)
    {
        // Get the FunctionSymbol for the current id
        auto infoPtr = corpus_.find(*functionIdIt);
        MRDOCS_CHECK_OR_CONTINUE(infoPtr);
        auto* function = infoPtr->asFunctionPtr();
        MRDOCS_CHECK_OR_CONTINUE(function);
        MRDOCS_CHECK_OR_CONTINUE(nameCounts[function->Name] > 1);

        // Check if the FunctionSymbol is unique
        std::ranges::subrange otherFunctionIds(
            std::next(functionIdIt),
            functionIds.end());
        auto isSameNameFunction = [&](SymbolID const& otherID) {
            auto const otherFunctionPtr = corpus_.find(otherID);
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
                MRDOCS_ASSERT(corpus_.find(equivalentOverloadsID));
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
                MRDOCS_ASSERT(corpus_.find(introducedOverloadsID));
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
            Symbol* otherInfoPtr = corpus_.find(*otherIt);
            MRDOCS_CHECK_OR_CONTINUE(otherInfoPtr);
            auto* otherFunction = otherInfoPtr->asFunctionPtr();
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

        [[maybe_unused]] bool const inserted = corpus_.info_
            .emplace(std::make_unique<OverloadsSymbol>(std::move(O)))
            .second;
        MRDOCS_ASSERT(inserted);
    }
}

namespace {
template <class T>
constexpr
auto
toDerivedView(std::vector<SymbolID> const& ids, Corpus& c)
{
    return ids |
       std::views::transform([&c](SymbolID const& id) {
            return c.find(id);
        }) |
       std::views::filter([](Symbol* infoPtr) {
            return infoPtr != nullptr;
       }) |
      std::views::transform([](Symbol* infoPtr) -> T* {
         return dynamic_cast<T*>(infoPtr);
      }) |
      std::views::filter([](T* ptr) {
         return ptr != nullptr;
      }) |
      std::views::transform([](T* ptr) -> T& {
         return *ptr;
      });
}
}

void
OverloadsFinalizer::
operator()(NamespaceSymbol& I)
{
    MRDOCS_CHECK_OR(!finalized_.contains(I.id));
    finalized_.emplace(I.id);

    foldOverloads(I.id, I.Members.Functions, true);
    for (RecordSymbol& RI: toDerivedView<RecordSymbol>(I.Members.Records, corpus_))
    {
        operator()(RI);
    }
    for (NamespaceSymbol& NI: toDerivedView<NamespaceSymbol>(I.Members.Namespaces, corpus_))
    {
        operator()(NI);
    }
    for (UsingSymbol& UI: toDerivedView<UsingSymbol>(I.Members.Usings, corpus_))
    {
        operator()(UI);
    }
}

void
OverloadsFinalizer::
operator()(RecordSymbol& I)
{
    MRDOCS_CHECK_OR(!finalized_.contains(I.id));
    finalized_.emplace(I.id);

    for (auto& b: I.Bases)
    {
        auto& BT = b.Type;
        MRDOCS_ASSERT(!BT.valueless_after_move());
        MRDOCS_CHECK_OR(BT->isNamed());
        auto& NT = BT->asNamed();
        MRDOCS_CHECK_OR(NT.Name);
        auto& NI = NT.Name->asName();
        MRDOCS_CHECK_OR(NI.id);
        Symbol* baseInfo = corpus_.find(NI.id);
        MRDOCS_CHECK_OR(baseInfo);
        auto* baseRecord = baseInfo->asRecordPtr();
        MRDOCS_CHECK_OR(baseRecord);
        operator()(*baseRecord);
    }
    foldOverloads(I.id, I.Interface.Public.Functions, false);
    foldOverloads(I.id, I.Interface.Protected.Functions, false);
    foldOverloads(I.id, I.Interface.Private.Functions, false);
    foldOverloads(I.id, I.Interface.Public.StaticFunctions, true);
    foldOverloads(I.id, I.Interface.Protected.StaticFunctions, true);
    foldOverloads(I.id, I.Interface.Private.StaticFunctions, true);
    for (RecordSymbol& RI: toDerivedView<RecordSymbol>(I.Interface.Public.Records, corpus_)) {
        operator()(RI);
    }
    for (RecordSymbol& RI: toDerivedView<RecordSymbol>(I.Interface.Protected.Records, corpus_)) {
        operator()(RI);
    }
    for (RecordSymbol& RI: toDerivedView<RecordSymbol>(I.Interface.Private.Records, corpus_)) {
        operator()(RI);
    }
}

void
OverloadsFinalizer::
operator()(UsingSymbol& I)
{
    MRDOCS_CHECK_OR(!finalized_.contains(I.id));
    finalized_.emplace(I.id);

    auto shadowFunctions = toDerivedView<FunctionSymbol>(I.ShadowDeclarations, corpus_);
    for (FunctionSymbol& FI: shadowFunctions)
    {
        Symbol* PI = corpus_.find(FI.Parent);
        MRDOCS_CHECK_OR_CONTINUE(PI);
        if (auto* NI = PI->asNamespacePtr())
        {
            operator()(*NI);
        }
        else if (auto* RI = PI->asRecordPtr())
        {
            operator()(*RI);
        }
        break;
    }
    foldOverloads(I.id, I.ShadowDeclarations, true);
}

} // mrdocs
