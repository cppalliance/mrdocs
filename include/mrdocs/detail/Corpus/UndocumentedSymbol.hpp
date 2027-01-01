//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_UNDOCUMENTEDSYMBOL_HPP
#define MRDOCS_API_DETAIL_CORPUS_UNDOCUMENTEDSYMBOL_HPP

#include <mrdocs/Metadata/Symbol/Source.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/Metadata/Symbol/SymbolKind.hpp>
#include <functional>
#include <string>
#include <unordered_set>
#include <utility>

namespace mrdocs::detail {

/** A symbol that has no documentation, kept to warn about it after extraction.

    It holds the ID, name, kind and location of the symbol, and whether
    the warning is certain, which is all the warning needs.

    The warning waits for finalization, so the corpus warns only about the
    symbols it still finds undocumented then.
*/
struct UndocumentedSymbol final {
    /// The ID of the symbol.
    SymbolID id;

    /// The qualified name of the symbol, used in the warning.
    std::string name;

    /// The kind of the symbol.
    SymbolKind kind;

    /// Where the symbol is declared.
    SourceInfo Loc;

    /** Whether the undocumented warning for this symbol is certain.

        Finalization can still suppress the warning for some symbols.
    */
    bool certainToWarn;

    /** Construct the record of an undocumented symbol.

        @param id_ The ID of the symbol.
        @param name_ The qualified name of the symbol.
        @param kind_ The kind of the symbol.
        @param certainToWarn_ Whether the warning is certain.
    */
    constexpr
    UndocumentedSymbol(
        SymbolID id_,
        std::string name_,
        SymbolKind kind_,
        bool certainToWarn_) noexcept
        : id(id_)
        , name(std::move(name_))
        , kind(kind_)
        , certainToWarn(certainToWarn_)
    {
    }
};

/** Hash an undocumented symbol by its SymbolID, so a symbol or an ID finds it.

    `is_transparent` lets @ref UndocumentedSymbolSet find a record by a
    bare `SymbolID`, without building a record.
*/
struct UndocumentedSymbolHasher {
    using is_transparent = void;

    /** Return the hash of a SymbolID.
    */
    std::size_t
    operator()(SymbolID const& I) const {
        return std::hash<SymbolID>()(I);
    }

    /** Return the hash of the SymbolID of a record.
    */
    std::size_t
    operator()(UndocumentedSymbol const& I) const {
        return std::hash<SymbolID>()(I.id);
    }
};

/** Compare undocumented symbols by their SymbolID, so a symbol or an ID finds them.

    It is the equality of @ref UndocumentedSymbolSet. Two records are
    equal when their IDs are, and `is_transparent` lets the set compare
    a record with a bare `SymbolID`.
*/
struct UndocumentedSymbolEqual {
    using is_transparent = void;

    /** Return `true` if two records have the same SymbolID.
    */
    bool
    operator()(
        UndocumentedSymbol const& a,
        UndocumentedSymbol const& b) const
    {
        return a.id == b.id;
    }

    /** Return `true` if the SymbolID of a record is the given SymbolID.
    */
    bool
    operator()(
        UndocumentedSymbol const& a,
        SymbolID const& b) const
    {
        return a.id == b;
    }

    /** Return `true` if the given SymbolID is the SymbolID of a record.
    */
    bool
    operator()(
        SymbolID const& a,
        UndocumentedSymbol const& b) const
    {
        return a == b.id;
    }
};

/** The set of undocumented symbols found during extraction, keyed by SymbolID.

    A record and its `SymbolID` both find the element, with one hash
    lookup. It is kept so the warnings about missing doc comments are
    issued after extraction.
*/
using UndocumentedSymbolSet = std::unordered_set<
    UndocumentedSymbol, UndocumentedSymbolHasher, UndocumentedSymbolEqual>;

} // mrdocs::detail

#endif // MRDOCS_API_DETAIL_CORPUS_UNDOCUMENTEDSYMBOL_HPP
