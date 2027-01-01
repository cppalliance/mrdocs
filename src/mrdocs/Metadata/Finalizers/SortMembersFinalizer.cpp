//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "SortMembersFinalizer.hpp"
#include "SymbolIDCompareForListingFn.hpp"
#include <algorithm>
#include <ranges>
#include <string>
#include <tuple>

namespace mrdocs {

void
SortMembersFinalizer::
sortMembers(std::vector<SymbolID>& ids)
{
    SymbolIDCompareForListingFn const pred{corpus_, config_};
    std::ranges::sort(ids, pred);
}

void
SortMembersFinalizer::
orderConstants(EnumSymbol const& E)
{
    std::string file;
    std::vector<std::tuple<unsigned, unsigned, SymbolID>> positions;
    positions.reserve(E.Constants.size());
    for (SymbolID const& id : E.Constants)
    {
        Optional<Symbol const&> const constant = corpus_.get(id);
        MRDOCS_CHECK_OR(constant);
        Optional<Location> const loc = getPrimaryLocation(*constant);
        MRDOCS_CHECK_OR(loc);
        if (positions.empty())
        {
            file = loc->FullPath;
        }
        MRDOCS_CHECK_OR(loc->FullPath == file);
        positions.emplace_back(loc->LineNumber, loc->ColumnNumber, id);
    }
    auto const position = [](auto const& entry)
    {
        return std::tie(std::get<0>(entry), std::get<1>(entry));
    };
    std::ranges::sort(positions, {}, position);
    MRDOCS_CHECK_OR(std::ranges::adjacent_find(positions, {}, position) ==
        positions.end());

    std::vector<SymbolID> ordered;
    ordered.reserve(positions.size());
    for (auto const& entry : positions)
    {
        ordered.push_back(std::get<2>(entry));
    }
    MRDOCS_CHECK_OR(ordered != E.Constants);
    corpus_.modify<EnumSymbol>(E.id, [&](EnumSymbol& I) {
        I.Constants = std::move(ordered);
    });
}

void
SortMembersFinalizer::
sortMembers(NamespaceTranche& T)
{
    // Sort every member bucket. The lists are found in the description,
    // so adding a member to NamespaceTranche (e.g. Macros) is sorted
    // automatically, with no hand-maintained list to keep in sync.
    describe::for_each_member<NamespaceTranche>([&](auto const d) {
        sortMembers(T.*d.pointer);
    });
}

void
SortMembersFinalizer::
sortMembers(RecordTranche& T)
{
    describe::for_each_member<RecordTranche>([&](auto const d) {
        sortMembers(T.*d.pointer);
    });
}

void
SortMembersFinalizer::
sortMembers(RecordInterface& I)
{
    sortMembers(I.Public);
    sortMembers(I.Protected);
    sortMembers(I.Private);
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
SortMembersFinalizer::
operator()(NamespaceSymbol const& I)
{
    // Sort a copy of the members, which the comparison reads the corpus
    // for, then store it in the namespace
    NamespaceTranche sorted = I.Members;
    sortMembers(sorted);
    SymbolID const id = I.id;
    corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
        N.Members = std::move(sorted);
    });
    NamespaceSymbol const& N = *corpus_.get<NamespaceSymbol>(id);

    // Recursively sort members of child namespaces, records, and overloads
    for (RecordSymbol const& RI: toDerivedView<RecordSymbol>(N.Members.Records, corpus_))
    {
        operator()(RI);
    }
    for (NamespaceSymbol const& RI: toDerivedView<NamespaceSymbol>(N.Members.Namespaces, corpus_))
    {
        operator()(RI);
    }
    for (OverloadsSymbol const& RI: toDerivedView<OverloadsSymbol>(N.Members.Functions, corpus_))
    {
        operator()(RI);
    }
}

void
SortMembersFinalizer::
operator()(RecordSymbol const& I)
{
    // Sort a copy of the members of all tranches if sorting is enabled
    // for records, then store it in the record
    SymbolID const id = I.id;
    if (config_.sortMembers)
    {
        RecordInterface sorted = I.Interface;
        sortMembers(sorted);
        corpus_.modify<RecordSymbol>(id, [&](RecordSymbol& R) {
            R.Interface = std::move(sorted);
        });
    }
    RecordSymbol const& R = *corpus_.get<RecordSymbol>(id);

    // Recursively sort members of child records and overloads
    for (RecordTranche const* T: {
             &R.Interface.Public, &R.Interface.Protected, &R.Interface.Private })
    {
        for (RecordSymbol const& RI: toDerivedView<RecordSymbol>(T->Records, corpus_))
        {
            operator()(RI);
        }
    }
    for (RecordTranche const* T: {
             &R.Interface.Public, &R.Interface.Protected, &R.Interface.Private })
    {
        for (OverloadsSymbol const& RI: toDerivedView<OverloadsSymbol>(T->Functions, corpus_))
        {
            operator()(RI);
        }
    }
    for (RecordTranche const* T: {
             &R.Interface.Public, &R.Interface.Protected, &R.Interface.Private })
    {
        for (OverloadsSymbol const& RI: toDerivedView<OverloadsSymbol>(T->StaticFunctions, corpus_))
        {
            operator()(RI);
        }
    }
}

void
SortMembersFinalizer::
operator()(OverloadsSymbol const& I)
{
    // Sort a copy of the member functions, then store it in the set
    std::vector<SymbolID> sorted = I.Members;
    sortMembers(sorted);
    corpus_.modify<OverloadsSymbol>(I.id, [&](OverloadsSymbol& O) {
        O.Members = std::move(sorted);
    });
}

} // mrdocs
