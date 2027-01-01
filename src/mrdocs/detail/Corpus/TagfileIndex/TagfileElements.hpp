//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEELEMENTS_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEELEMENTS_HPP

// The elements of a tagfile, walked over the tokens of a `TagfileTokenizer`.

#include "TagfileTokenizer.hpp"
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace mrdocs::detail::tagfile {

/*  Return the error for an element the tagfile ends inside of.

    A file cut short, as by an interrupted download, names only part of the
    symbols, so it is rejected.
*/
Error
leftOpen(std::string_view element, std::size_t line);

/*  Return the error for a closing tag that does not close the element still open.

    An example is `</filename>` while `name` is open.
*/
Error
closedOutOfTurn(
    std::string_view closed,
    std::string_view open,
    std::size_t line);

/*  Read the text of an element known to hold nothing else, left at its
    close.

    For `<name>std::FILE</name>`, called just after the `<name>` was read,
    it returns "std::FILE" and leaves the tokenizer after `</name>`. An
    element nested inside is an error.

    # Example
    @code{.cpp}
    TagfileTokenizer tokenizer("std::FILE</name>");
    Expected<std::string> const name =
        readElementText(tokenizer, "name");
    std::string const& nameText = name.value();
    assert(nameText == "std::FILE");
    @endcode
*/
Expected<std::string>
readElementText(TagfileTokenizer& tokenizer, std::string_view element);

/*  Skip everything up to the close of the element just opened.

    Elements nested inside are skipped with it. A tag that closes out of
    turn, or the end of the tagfile inside it, is an error.

    Skipping one whole lets a tagfile carry elements a reader has no use for,
    while a file that ends inside one is still rejected.
*/
Expected<void>
skipElement(TagfileTokenizer& tokenizer, std::string_view element);

/*  Read each element inside the one just opened, in turn.

    An element the reader has no use for is skipped whole, so a tagfile
    may carry any number of them, holding anything, at no cost. What it
    must carry is the closing tag: a file that ends before it has been
    cut short, and is rejected rather than read as far as it goes.

    # Example
    @code{.cpp}
    TagfileTokenizer tokenizer(
        "<compound><name>std::FILE</name><filename/></compound>");
    Expected<Token> const root = tokenizer.next();
    std::string_view const rootName = root.value().name;
    assert(rootName == "compound");
    std::vector<std::string> opened;
    Expected<void> const result = readChildren(tokenizer, "compound",
        [&](Token const& token) -> Expected<bool>
        {
            opened.emplace_back(token.name);
            return false;
        });
    bool const readAll = result.has_value();
    assert(readAll);
    std::size_t const count = opened.size();
    assert(count == 1);
    assert(opened[0] == "name");
    @endcode
    The `<name>` opens and is closed later, so it is passed to the
    callback, which declines it and has it skipped whole. The
    `<filename/>` closes where it opens, so it is never passed at all,
    and the walk ends at `</compound>`.

    @param tokenizer The tokenizer, positioned just after the opening tag.
    @param element The name in that opening tag. Its closing tag ends
        the walk.
    @param onChild Called with the opening token of each child that has a
        separate closing tag (a self-closing child such as `<filename/>`
        is passed over without a call). It returns `Expected<bool>`: an
        error ends the walk, `true` means it read the child up to its
        close, and `false` means the child is skipped whole.

    A close that names another element, or the end of the tagfile, is an error.
*/
template <class OnChild>
requires std::is_invocable_r_v<Expected<bool>, OnChild&, Token const&>
Expected<void>
readChildren(
    TagfileTokenizer& tokenizer,
    std::string_view element,
    OnChild onChild)
{
    Expected<void> result;
    bool open = true;
    while (open && result.has_value())
    {
        MRDOCS_TRY(Token token, tokenizer.next());
        if (token.kind == TokenKind::Close && token.name == element)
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
        else if (token.kind == TokenKind::Open)
        {
            MRDOCS_TRY(bool const handled, onChild(token));
            if (!handled)
            {
                result = skipElement(tokenizer, token.name);
            }
        }
    }
    return result;
}

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEELEMENTS_HPP
