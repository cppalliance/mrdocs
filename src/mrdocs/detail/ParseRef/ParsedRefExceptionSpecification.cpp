//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefExceptionSpecification.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefBrackets.hpp"
#include "ParsedRefSpaces.hpp"
#include <mrdocs/Support/String/String.hpp>
#include <string_view>
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefExceptionSpecification& value)
{
    // https://en.cppreference.com/w/cpp/language/noexcept_spec
    ParsedRefExceptionSpecification result;
    NoexceptInfo& specification = result.Value;
    ParsedRefSpaces spaces;
    ParsedRefBrackets brackets;
    char const* it = first;
    if (char const* const end = keywordEnd(first, last, "noexcept"))
    {
        specification.Implicit = false;
        it = parse(end, last, spaces).ptr;
        if (it != last && *it == '(')
        {
            if (ParseResult const read = parse(it, last, brackets))
            {
                specification.Operand =
                    trim(std::string_view(it + 1, read.ptr - it - 2));
                specification.Kind =
                    specification.Operand == "true" ? NoexceptKind::True :
                    specification.Operand == "false" ? NoexceptKind::False :
                    NoexceptKind::Dependent;
                it = read.ptr;
            }
        }
    }
    else if (char const* const keyword = keywordEnd(first, last, "throw"))
    {
        it = parse(keyword, last, spaces).ptr;
        ParseResult const read = it != last && *it == '('
            ? parse(it, last, brackets)
            : mismatch(it);
        if (!read)
        {
            return failure(
                it, "expected '(...)' in 'throw' exception specification");
        }
        if (trim(std::string_view(it + 1, read.ptr - it - 2)).empty())
        {
            specification.Implicit = false;
            specification.Operand = "true";
            specification.Kind = NoexceptKind::True;
        }
        it = read.ptr;
    }
    value = std::move(result);
    return parsed(it);
}

} // mrdocs::detail
