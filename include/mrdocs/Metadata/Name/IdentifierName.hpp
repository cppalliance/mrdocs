//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_NAME_IDENTIFIERNAME_HPP
#define MRDOCS_API_METADATA_NAME_IDENTIFIERNAME_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Metadata/Name/NameBase.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>

namespace mrdocs {

/** Represents an identifier

    This class is used to represent an identifier
    that could be in the corpus or not.

    When the symbol is in the corpus, the `id`
    field will be set to the symbol ID of the
    symbol.

    When the symbol is not in the corpus,
    the `id` field will be set to `SymbolID::invalid`.
*/
struct MRDOCS_VISIBLE IdentifierName final
    : NameCommonBase<NameKind::Identifier>
{
    /** Default-construct an identifier with kind Identifier.
    */
    constexpr
    IdentifierName() noexcept = default;

    /** Compare identifiers by their base name state.
    */
    auto
    operator<=>(IdentifierName const& other) const
    {
        // A call of the member: `a <=> b` also considers the operator of
        // described types, which asks for the derived classes of `Name`
        // before their list is declared, and GCC keeps that answer
        return asName().operator<=>(other.asName());
    }

    /** Return `true` when two identifiers compare equal with `<=>`.
    */
    bool
    operator==(IdentifierName const& other) const
    {
        // A call of the member, as in `<=>`: `*this <=> other` asks if this
        // class describes its members before the macro below describes them
        return std::is_eq(this->operator<=>(other));
    }
};

MRDOCS_DESCRIBE_STRUCT(IdentifierName, (NameCommonBase<NameKind::Identifier>), ())

} // mrdocs

#endif // MRDOCS_API_METADATA_NAME_IDENTIFIERNAME_HPP
