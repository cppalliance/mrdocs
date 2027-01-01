//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "SpecializationFinalizer.hpp"
#include "SymbolIDCompareForListingFn.hpp"
#include <mrdocs/Support/Error/Assert.hpp>
#include <algorithm>
#include <ranges>

namespace mrdocs {

namespace {

// Return the `SymbolID` of the primary class template that a
// deduction guide deduces, or `SymbolID::invalid` when it
// cannot be determined.
SymbolID
deducedPrimaryID(GuideSymbol const& guide)
{
    if (guide.Deduced.valueless_after_move()
        || !guide.Deduced->isNamed())
    {
        return SymbolID::invalid;
    }
    NamedType const& namedType = guide.Deduced->asNamed();
    if (namedType.Name.valueless_after_move())
    {
        return SymbolID::invalid;
    }
    return namedType.Name->id;
}

} // (unnamed)

void
SpecializationFinalizer::
processRecord(RecordSymbol const& I)
{
    if (!I.Template
        || I.Template->specializationKind() == TemplateSpecKind::Primary)
    {
        return;
    }
    Optional<RecordSymbol const&> primary =
        corpus_.get<RecordSymbol>(I.Template->Primary);
    if (!primary
        || primary->Extraction != ExtractionMode::Regular)
    {
        return;
    }
    SymbolID const id = I.id;
    corpus_.modify<RecordSymbol>(primary->id, [&](RecordSymbol& P) {
        P.Specializations.push_back(id);
    });
    bool const found = corpus_.modify<RecordSymbol>(id, [](RecordSymbol& self) {
        self.IsListedOnPrimary = true;
    });
    MRDOCS_ASSERT(found);
}

void
SpecializationFinalizer::
processFunction(FunctionSymbol const& I)
{
    if (!I.Template
        || I.Template->specializationKind() == TemplateSpecKind::Primary)
    {
        return;
    }
    Optional<FunctionSymbol const&> primary =
        corpus_.get<FunctionSymbol>(I.Template->Primary);
    if (!primary
        || primary->Extraction != ExtractionMode::Regular)
    {
        return;
    }
    SymbolID const id = I.id;
    corpus_.modify<FunctionSymbol>(primary->id, [&](FunctionSymbol& P) {
        P.Specializations.push_back(id);
    });
    bool const found = corpus_.modify<FunctionSymbol>(id, [](FunctionSymbol& self) {
        self.IsListedOnPrimary = true;
    });
    MRDOCS_ASSERT(found);
}

void
SpecializationFinalizer::
processGuide(GuideSymbol const& I)
{
    SymbolID const deducedId = deducedPrimaryID(I);
    if (!deducedId)
    {
        return;
    }
    Optional<RecordSymbol const&> deduced = corpus_.get<RecordSymbol>(deducedId);
    if (!deduced
        || deduced->Extraction != ExtractionMode::Regular)
    {
        return;
    }
    SymbolID const id = I.id;
    corpus_.modify<RecordSymbol>(deducedId, [&](RecordSymbol& D) {
        D.DeductionGuides.push_back(id);
    });
}

void
SpecializationFinalizer::
sortBackPointers(std::vector<SymbolID> const& ids)
{
    // The lists are sorted in copies, since the order reads the corpus,
    // and the copies then replace the lists
    SymbolIDCompareForListingFn const pred{corpus_, config_};
    for (SymbolID const& id : ids)
    {
        if (Optional<RecordSymbol const&> R = corpus_.get<RecordSymbol>(id))
        {
            if (!R->Specializations.empty() || !R->DeductionGuides.empty())
            {
                std::vector<SymbolID> specializations = R->Specializations;
                std::vector<SymbolID> guides = R->DeductionGuides;
                std::ranges::sort(specializations, pred);
                std::ranges::sort(guides, pred);
                corpus_.modify<RecordSymbol>(id, [&](RecordSymbol& record) {
                    record.Specializations = std::move(specializations);
                    record.DeductionGuides = std::move(guides);
                });
            }
        }
        else if (Optional<FunctionSymbol const&> F = corpus_.get<FunctionSymbol>(id))
        {
            if (!F->Specializations.empty())
            {
                std::vector<SymbolID> specializations = F->Specializations;
                std::ranges::sort(specializations, pred);
                corpus_.modify<FunctionSymbol>(id, [&](FunctionSymbol& function) {
                    function.Specializations = std::move(specializations);
                });
            }
        }
    }
}

void
SpecializationFinalizer::
build()
{
    // The IDs are collected first because changing a symbol takes it out
    // of the table and puts it back, which changes the order of the
    // iteration
    std::vector<SymbolID> ids;
    ids.reserve(corpus_.size());
    for (Symbol const& I : corpus_)
    {
        ids.push_back(I.id);
    }
    for (SymbolID const& id : ids)
    {
        Optional<Symbol const&> I = corpus_.get(id);
        MRDOCS_CHECK_OR_CONTINUE(I);
        if (I->Extraction == ExtractionMode::Regular)
        {
            if (I->isRecord())
            {
                processRecord(I->asRecord());
            }
            else if (I->isFunction())
            {
                processFunction(I->asFunction());
            }
            else if (I->isGuide())
            {
                processGuide(I->asGuide());
            }
        }
    }
    sortBackPointers(ids);
}

} // mrdocs
