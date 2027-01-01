//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEREFRESULT_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEREFRESULT_HPP

#include <mrdocs/Support/String/Parse.hpp>
#include <stdexcept>
#include <string>
#include <string_view>

namespace mrdocs::detail {

/*  Return the result of a rule that read up to `ptr`.

    @param ptr One past the last character read.
*/
inline
ParseResult
parsed(char const* const ptr)
{
    return ParseResult{ptr, Error()};
}

// The reason of a result that only says that a rule does not match
inline constexpr std::string_view mismatchReason = "no match";

/*  Return an error that holds `reason` and no source location.

    Rules are tried and rejected all the time, and an error that formats
    where it was made costs more than reading a short rule.
*/
inline
Error
ruleError(std::string_view const reason)
{
    return Error(std::runtime_error(std::string(reason)));
}

/*  Return the result of a rule that does not match, stopped at `ptr`.

    The error is one static value, so the rule that needed this one can give
    its own message at no cost.
*/
inline
ParseResult
mismatch(char const* const ptr)
{
    static Error const error = ruleError(mismatchReason);
    return ParseResult{ptr, error};
}

/*  Return the result of a rule that fails with a message.

    @param ptr Where the problem is.
    @param message The message.
*/
inline
ParseResult
failure(char const* const ptr, std::string_view const message)
{
    return ParseResult{ptr, ruleError(message)};
}

/*  Return the failure of an inner rule, or `message` when it has none.

    The innermost rule that has a message knows the most about the problem.

    @param inner The result of the inner rule. A success has nothing to
    say either.
    @param ptr Where the problem is, when `inner` has no message.
    @param message The message, when `inner` has none.
*/
inline
ParseResult
failureOr(
    ParseResult inner,
    char const* const ptr,
    std::string_view const message)
{
    if (!inner && inner.ec.reason() != mismatchReason)
    {
        return inner;
    }
    return failure(ptr, message);
}

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEREFRESULT_HPP
