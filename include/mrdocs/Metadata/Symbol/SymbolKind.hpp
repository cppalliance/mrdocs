//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_SYMBOL_SYMBOLKIND_HPP
#define MRDOCS_API_METADATA_SYMBOL_SYMBOLKIND_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <cstdint>

namespace mrdocs {

/** The value that selects the `Info` variant of a symbol.

    The underlying type is the smallest integer that fits the
    enumerators, because `detail::tagfile::TagfileEntry` stores the kind
    in one byte and stays 32 bytes wide.
*/
enum class SymbolKind : std::uint8_t {
  /// Kind is not specified.
  None = 0,
#define INFO(Type) Type,
#include <mrdocs/Metadata/Symbol/SymbolNodes.inc>
};

// Described from SymbolNodes.inc (the same source that defines the enum),
// which excludes the leading None sentinel.
MRDOCS_DESCRIBE_ENUM_BEGIN(SymbolKind)
#define INFO(Name) MRDOCS_ENUM_ENTRY(SymbolKind, Name)
#include <mrdocs/Metadata/Symbol/SymbolNodes.inc>
MRDOCS_DESCRIBE_ENUM_END(SymbolKind)

/** Count the number of SymbolKind enumerators.
    @return Number of `SymbolKind` values generated from SymbolNodes.inc.
*/
consteval
int
countSymbolKind()
{
    int count = 0;
#define INFO(Type) count++;
#include <mrdocs/Metadata/Symbol/SymbolNodes.inc>
    return count;
}

// The count fits the one byte the underlying type of `SymbolKind` takes
static_assert(countSymbolKind() < 256);

} // mrdocs

#endif // MRDOCS_API_METADATA_SYMBOL_SYMBOLKIND_HPP
