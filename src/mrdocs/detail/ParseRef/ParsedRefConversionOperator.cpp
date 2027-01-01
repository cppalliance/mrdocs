//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefConversionOperator.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefDeclSpecifiers.hpp"
#include "ParsedRefPointerOperator.hpp"
#include "ParsedRefSpaces.hpp"
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefConversionOperator& value)
{
    char const* const keyword = keywordEnd(first, last, "operator");
    if (!keyword)
    {
        return mismatch(first);
    }
    ParsedRefSpaces spaces;
    ParsedRefDeclSpecifiers specifiers;
    ParseResult read =
        parse(parse(keyword, last, spaces).ptr, last, specifiers);
    if (!read)
    {
        return read;
    }
    // The white space after the type is not part of the name
    auto const trimEnd = [first](char const* const it)
    {
        char const* end = it;
        while (end != first && isSpace(end[-1]))
        {
            --end;
        }
        return end;
    };
    char const* end = trimEnd(read.ptr);
    Polymorphic<Type>& type = *specifiers.Type;
    while (!type->isLValueReference() && !type->isRValueReference())
    {
        ParsedRefPointerOperator pointer;
        ParseResult next =
            parse(parse(end, last, spaces).ptr, last, pointer);
        if (!next)
        {
            if (next.ec.reason() != mismatchReason)
            {
                return next;
            }
            break;
        }
        applyPointerOperator(std::move(pointer), type);
        end = trimEnd(next.ptr);
    }
    value.Type = std::move(specifiers.Type);
    return parsed(end);
}

} // mrdocs::detail
