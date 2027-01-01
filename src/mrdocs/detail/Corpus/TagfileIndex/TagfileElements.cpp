//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "TagfileElements.hpp"
#include <mrdocs/Support/Error/Error.hpp>
#include <string>
#include <utility>
#include <vector>

namespace mrdocs::detail::tagfile {

/*  Return the error for an element the tagfile ends inside of.

    A file cut short, as by an interrupted download, names only part of the
    symbols, so it is rejected.
*/
Error
leftOpen(std::string_view element, std::size_t line)
{
    return formatError(
        "\"{}\" is still open on line {}, where the tagfile ends",
        element, line);
}

/*  Return the error for a closing tag that does not close the element
    still open.
*/
Error
closedOutOfTurn(
    std::string_view closed,
    std::string_view open,
    std::size_t line)
{
    return formatError(
        "\"{}\" is closed on line {} of a tagfile, while \"{}\" is open",
        closed, line, open);
}

/*  Read the text of an element known to hold nothing else, at its close.

    # Algorithm
    Text tokens accumulate into one string until the close that names
    `element`; any nested tag, a close of another name or the end of the
    file becomes an error with the matching message above.
*/
Expected<std::string>
readElementText(TagfileTokenizer& tokenizer, std::string_view element)
{
    Expected<std::string> result;
    std::string text;
    bool open = true;
    while (open && result.has_value())
    {
        MRDOCS_TRY(Token token, tokenizer.next());
        if (token.kind == TokenKind::Text)
        {
            text += token.text;
        }
        else if (token.kind == TokenKind::Close && token.name == element)
        {
            open = false;
        }
        else if (token.kind == TokenKind::Close)
        {
            result = Unexpected(closedOutOfTurn(
                token.name, element, tokenizer.line()));
        }
        else if (token.kind == TokenKind::End)
        {
            result = Unexpected(leftOpen(element, tokenizer.line()));
        }
        else
        {
            result = Unexpected(formatError(
                "\"{}\" holds a \"{}\" on line {} of a tagfile",
                element, token.name, tokenizer.line()));
        }
    }
    if (result.has_value())
    {
        result = std::move(text);
    }
    return result;
}

/*  Everything up to the close of the element just opened, discarded.

    # Algorithm
    The names of the open elements sit on a stack; an opening tag pushes
    its name and a close pops the name it matches. The stack is empty
    when the close of `element` is read. A close that matches no name on
    the stack, or the end of the file, is an error.
*/
Expected<void>
skipElement(TagfileTokenizer& tokenizer, std::string_view element)
{
    Expected<void> result;
    std::vector<std::string_view> open{element};
    while (!open.empty() && result.has_value())
    {
        MRDOCS_TRY(Token token, tokenizer.next());
        if (token.kind == TokenKind::Open)
        {
            open.push_back(token.name);
        }
        else if (token.kind == TokenKind::Close && token.name == open.back())
        {
            open.pop_back();
        }
        else if (token.kind == TokenKind::Close)
        {
            result = Unexpected(closedOutOfTurn(
                token.name, open.back(), tokenizer.line()));
        }
        else if (token.kind == TokenKind::End)
        {
            result = Unexpected(leftOpen(open.back(), tokenizer.line()));
        }
    }
    return result;
}

} // mrdocs::detail::tagfile
