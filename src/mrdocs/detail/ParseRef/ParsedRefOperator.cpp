//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefOperator.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefSpaces.hpp"
#include <mrdocs/Support/Error/Assert.hpp>
#include <string_view>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefOperator& value)
{
    if (!startsWith(first, last, "operator"))
    {
        return mismatch(first);
    }
    ParsedRefSpaces spaces;
    char const* const symbol = parse(first + 8, last, spaces).ptr;
    auto const store = [&value](OperatorKind const kind)
    {
        value.Operator = kind;
        value.Name = getOperatorName(kind, true);
    };

    // The operators that hold the characters that end the others
    for (std::string_view const conflicting:
         {"()", "<=>", "<<=", "<<", "<=", "<"})
    {
        if (startsWith(symbol, last, conflicting))
        {
            OperatorKind const kind = getOperatorKindFromSuffix(conflicting);
            MRDOCS_ASSERT(kind != OperatorKind::None);
            store(kind);
            return parsed(symbol + conflicting.size());
        }
    }

    char const* end = symbol;
    while (end != last &&
        std::string_view("<(.: ").find(*end) == std::string_view::npos)
    {
        ++end;
    }
    if (end == symbol)
    {
        return failure(symbol, "expected operator specifier");
    }
    OperatorKind const kind =
        getOperatorKindFromSuffix(std::string_view(symbol, end - symbol));
    if (kind == OperatorKind::None)
    {
        return mismatch(first);
    }
    store(kind);
    return parsed(end);
}

} // mrdocs::detail
