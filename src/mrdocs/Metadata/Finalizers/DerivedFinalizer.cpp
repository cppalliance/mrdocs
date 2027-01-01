//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "DerivedFinalizer.hpp"
#include "SymbolIDCompareForListingFn.hpp"
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mrdocs {

void
DerivedFinalizer::
build()
{
    // The pairs of a public base and a record derived from it, collected
    // first because changing a symbol takes it out of the table and puts
    // it back, which changes the order of the iteration
    std::vector<std::pair<SymbolID, SymbolID>> derivations;
    for (auto const& I : corpus_.symbols_)
    {
        MRDOCS_ASSERT(!I.valueless_after_move());
        MRDOCS_CHECK_OR_CONTINUE(I->Extraction == ExtractionMode::Regular);
        MRDOCS_CHECK_OR_CONTINUE(I->isRecord());
        auto const& record = I->asRecord();
        MRDOCS_CHECK_OR_CONTINUE(!record.Bases.empty());
        for (BaseInfo const& base: record.Bases)
        {
            MRDOCS_CHECK_OR_CONTINUE(base.Access == AccessKind::Public);
            MRDOCS_CHECK_OR_CONTINUE(base.Type);
            MRDOCS_ASSERT(!base.Type.valueless_after_move());
            MRDOCS_CHECK_OR_CONTINUE(base.Type->isNamed());
            auto const& namedType = base.Type->asNamed();
            MRDOCS_CHECK_OR_CONTINUE(namedType.Name);
            SymbolID const namedSymbolID = namedType.Name->id;
            MRDOCS_CHECK_OR_CONTINUE(namedSymbolID != SymbolID::invalid);
            derivations.emplace_back(namedSymbolID, record.id);
        }
    }
    // Each base is changed once, with every record derived from it, in
    // the order of the iteration above
    std::unordered_map<SymbolID, std::vector<SymbolID>> derivedOf;
    std::vector<SymbolID> bases;
    for (auto const& [baseId, derivedId] : derivations)
    {
        auto const [it, isNew] = derivedOf.try_emplace(baseId);
        if (isNew)
        {
            bases.push_back(baseId);
        }
        it->second.push_back(derivedId);
    }
    for (SymbolID const& baseId : bases)
    {
        Optional<RecordSymbol const&> baseRecord = corpus_.get<RecordSymbol>(baseId);
        MRDOCS_CHECK_OR_CONTINUE(baseRecord);
        MRDOCS_CHECK_OR_CONTINUE(baseRecord->Extraction == ExtractionMode::Regular);
        // The order compares the derived records, and reads the corpus for
        // them, so it runs before the base is changed
        std::vector<SymbolID> derived = baseRecord->Derived;
        for (SymbolID const& derivedId : derivedOf[baseId])
        {
            MRDOCS_CHECK_OR_CONTINUE(!contains(derived, derivedId));
            insertSorted(
                derived,
                derivedId,
                SymbolIDCompareForListingFn{corpus_, config_});
        }
        corpus_.modify<RecordSymbol>(baseId, [&](RecordSymbol& base) {
            base.Derived = std::move(derived);
        });
    }
}

} // mrdocs
