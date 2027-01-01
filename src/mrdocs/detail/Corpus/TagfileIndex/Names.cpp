//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "Names.hpp"
#include <mrdocs/Support/String/String.hpp>

namespace mrdocs::detail::tagfile {

std::string_view
withoutParenthesizedSuffix(std::string_view name)
{
    std::string_view const callOperator = "operator()";
    std::size_t const operatorAt = name.rfind(callOperator);
    std::size_t const from = operatorAt == std::string_view::npos
        ? 0
        : operatorAt + callOperator.size();
    return rtrim(name.substr(0, name.find('(', from)));
}

std::optional<ParsedRef>
parseName(std::string_view name)
{
    ParsedRef ref;
    if (!mrdocs::parse(name, ref))
    {
        return std::nullopt;
    }
    return ref;
}

std::optional<ParsedRef>
parseDeclarator(std::string_view declarator)
{
    ParsedRef ref;
    char const* const last = declarator.data() + declarator.size();
    ParseResult const result =
        mrdocs::detail::parse(declarator.data(), last, ref);
    if (!result || (!ref.HasFunctionParameters && result.ptr != last))
    {
        return std::nullopt;
    }
    return ref;
}

} // mrdocs::detail::tagfile
