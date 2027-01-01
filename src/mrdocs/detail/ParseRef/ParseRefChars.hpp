//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEREFCHARS_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEREFCHARS_HPP

#include <algorithm>
#include <cctype>
#include <string_view>

namespace mrdocs::detail {

/*  Return whether the character is a decimal digit.

    @param c The character.
*/
constexpr
bool
isDigit(char const c)
{
    return c >= '0' && c <= '9';
}

/*  Return whether the character can start an identifier.

    @param c The character.
*/
constexpr
bool
isIdentifierStart(char const c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

/*  Return whether the character can follow the first one of an identifier.

    @param c The character.
*/
constexpr
bool
isIdentifierContinuation(char const c)
{
    return isIdentifierStart(c) || isDigit(c);
}

/*  Return whether the character is white space.

    `std::isspace` is undefined for a negative `char`.

    @param c The character.
*/
inline
bool
isSpace(char const c)
{
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

/*  Return whether the character starts a literal.

    Testing the character first is cheaper than a rule that does not match.

    @param c The character.
*/
constexpr
bool
isQuote(char const c)
{
    return c == '\'' || c == '"';
}

/*  Return whether the character opens a bracketed text.

    # Example
    `isOpenBracket('[')` is true and `isOpenBracket('<')` is false.

    @param c The character.
*/
constexpr
bool
isOpenBracket(char const c)
{
    return c == '(' || c == '[' || c == '{';
}

/*  Return whether the character closes a bracketed text.

    # Example
    `isCloseBracket(']')` is true and `isCloseBracket('>')` is false.

    @param c The character.
*/
constexpr
bool
isCloseBracket(char const c)
{
    return c == ')' || c == ']' || c == '}';
}

/*  Return whether an operator of an expression can start with the character.

    # Example
    It is true for the `-` of `->`, and false for `>`.

    @param c The character.
*/
constexpr
bool
startsOperatorToken(char const c)
{
    return c == '<' || c == '-';
}

/*  Return whether a `ParsedRefUnit` can start with the character.

    # Example
    It is true for `(` and for `'`, and false for `a`.

    @param c The character.
*/
constexpr
bool
startsUnit(char const c)
{
    return startsOperatorToken(c) || isQuote(c) || isOpenBracket(c);
}

/*  Return whether the text `str` comes next.

    @param first The next character.
    @param last One past the last character.
    @param str The text.
*/
inline
bool
startsWith(
    char const* const first,
    char const* const last,
    std::string_view const str)
{
    return std::string_view(first, last - first).starts_with(str);
}

/*  Return the end of the word `word`, when it comes next as a whole word.

    # Example
    On `int x`, `keywordEnd(first, last, "int")` is the space. On
    `integer`, it is null.

    @param first The next character.
    @param last One past the last character.
    @param word The word.
*/
inline
char const*
keywordEnd(
    char const* const first,
    char const* const last,
    std::string_view const word)
{
    // Most words differ at the first character, which is cheaper to see
    if (first == last || *first != word.front() ||
        !startsWith(first, last, word))
    {
        return nullptr;
    }
    char const* const end = first + word.size();
    return end != last && isIdentifierContinuation(*end) ? nullptr : end;
}

/*  Return whether a word that can be part of a type, and is no name, comes next.

    # Example
    At the second word of each parameter:

    - `f(long double)`: true, `double` is part of the type.
    - `f(long const x)`: true, `const` is part of the type.
    - `f(long x)`: false, `x` is the name of the parameter.
    - `f(long int_)`: false, `int_` is a name too.

    `long`, `short`, `signed` and `unsigned` are types on their own, so what
    follows is the rest of the type or a name.

    @param first The next character.
    @param last One past the last character.
*/
inline
bool
startsWithTypeKeyword(char const* const first, char const* const last)
{
    static constexpr std::string_view words[] = {
        "const",    "volatile", "signed",   "unsigned", "short",
        "long",     "char",     "char8_t",  "char16_t", "char32_t",
        "wchar_t",  "bool",     "int",      "float",    "double",
        "void",     "auto",     "decltype", "class",    "struct",
        "union",    "typename", "enum",     "__int128" };
    return std::ranges::any_of(
        words,
        [&](std::string_view const word)
        {
            return keywordEnd(first, last, word) != nullptr;
        });
}

/*  Return the first character that is not a blank, the character `' '`.

    # Example
    On `  <int>`, it is the `<`. On a tab, it is the tab.

    Some punctuation is only looked for past blanks, not past every kind of
    white space, which `ParsedRefSpaces` moves over.

    @param first The next character.
    @param last One past the last character.
*/
inline
char const*
afterBlanks(char const* first, char const* const last)
{
    while (first != last && *first == ' ')
    {
        ++first;
    }
    return first;
}

/*  Return whether a `<` that can open a list comes next.

    # Example
    It is true at the `<` of `a<b>`, and false at those of `a<<2` and `a<=b`.

    @param first The next character.
    @param last One past the last character.
*/
inline
bool
opensAngle(char const* const first, char const* const last)
{
    return first != last && *first == '<' && !startsWith(first, last, "<<") &&
        !startsWith(first, last, "<=");
}

/*  Return whether a `>=` with white space before it comes next.

    # Example
    It is true at the `>` of `a >= b`, and false at the one of `a>=b`.

    Such a `>=` can be an operator, where `>=` with no space closes a list.

    @param first The next character.
    @param last One past the last character.
    @param textBegin The first character of the text, where nothing comes
    before.
*/
inline
bool
isSpacedGreaterEqual(
    char const* const first,
    char const* const last,
    char const* const textBegin)
{
    return startsWith(first, last, ">=") && first != textBegin &&
        isSpace(first[-1]);
}

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEREFCHARS_HPP
