//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefType.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefDeclarator.hpp"
#include "ParsedRefDeclSpecifiers.hpp"
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefType& value,
    ParsedRefContext const context)
{
    // https://en.cppreference.com/w/cpp/language/function#Parameter_list
    ParsedRefDeclSpecifiers specifiers;
    ParseResult read = parse(first, last, specifiers, context);
    if (!read)
    {
        return failureOr(
            std::move(read), first, "expected parameter qualified type");
    }
    // A name is accepted, and only said to be there
    ParsedRefDeclarator declarator;
    declarator.Type = std::move(specifiers.Type);
    ParseResult result = parse(read.ptr, last, declarator, context);
    if (!result)
    {
        return failureOr(
            std::move(result), read.ptr, "expected abstract declarator");
    }
    value.Value = std::move(declarator.Type);
    value.HasName = declarator.HasName;
    return result;
}

} // mrdocs::detail
