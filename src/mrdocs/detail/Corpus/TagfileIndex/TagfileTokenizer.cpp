//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "TagfileTokenizer.hpp"
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <llvm/Support/ConvertUTF.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs::detail::tagfile {

namespace {

/*  Return true when `c` separates the parts of a tag: a blank, tab or line break.
*/
bool
isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/*  Return true when `c` can begin the name in a tag.

    XML allows `_` and `:` besides letters, so such a tag is read as a name
    rather than called malformed.
*/
bool
isNameStart(char c)
{
    return isAlphabetic(c) || c == '_' || c == ':';
}

/*  Return true when `c` can continue a name in a tag.
*/
bool
isNameChar(char c)
{
    return isNameStart(c) || isDigit(c) || c == '-' || c == '.';
}

/*  Return true when `c` can stand between the `&` and the `;` of a reference.

    Stopping at any other character reports the `&` of `a & b` without
    reading on to a `;` further in the file.
*/
bool
isReferenceChar(char c)
{
    return isAlphabetic(c) || isDigit(c) || c == '#';
}

/*  Return the character a named reference stands for, if XML
    predefines it.

    The five names are `lt` for `<`, `gt` for `>`, `amp` for `&`, `quot`
    for `"` and `apos` for `'`; any other name is no predefined entity.

    A tagfile may therefore write `&amp;` for an ampersand, but no entity that
    a document type could declare.
*/
std::optional<char>
namedEntity(std::string_view body)
{
    using Entity = std::pair<std::string_view, char>;
    static constexpr Entity predefined[] = {
        {"lt", '<'},
        {"gt", '>'},
        {"amp", '&'},
        {"quot", '"'},
        {"apos", '\''}
    };
    Entity const* const entry =
        std::ranges::find(predefined, body, &Entity::first);
    return entry != std::ranges::end(predefined)
        ? std::optional<char>(entry->second)
        : std::nullopt;
}

/*  Return true when XML allows a control character in a document: tab, line feed or carriage return.
*/
bool
isAllowedControl(unsigned code)
{
    return code == '\t' || code == '\n' || code == '\r';
}

/*  Return the UTF-8 text a character reference stands for, or nothing.

    The result is nothing if the reference names no character XML allows:
    the digits may be missing, or not all digits, or name a control
    character other than a tab or a line break, a surrogate, or a code
    point past the end of Unicode.

    @param digits What follows the `#`, read as hexadecimal if it starts
        with an `x` and as decimal otherwise.
*/
std::optional<std::string>
referencedCharacter(std::string_view digits)
{
    std::optional<std::string> result;
    bool const hex = digits.starts_with("x") || digits.starts_with("X");
    std::string_view const number = hex ? digits.substr(1) : digits;
    char const* const last = number.data() + number.size();
    unsigned code = 0;
    std::from_chars_result const parsed =
        std::from_chars(number.data(), last, code, hex ? 16 : 10);
    std::array<char, UNI_MAX_UTF8_BYTES_PER_CODE_POINT> buffer{};
    char* end = buffer.data();
    if (!number.empty()
        && parsed.ec == std::errc{}
        && parsed.ptr == last
        && (code >= 0x20 || isAllowedControl(code))
        && llvm::ConvertCodePointToUTF8(code, end))
    {
        result.emplace(buffer.data(), end);
    }
    return result;
}

/*  Return the text a reference stands for.

    That is the five names XML predefines, plus the numeric references,
    which a tagfile uses for anything outside plain ASCII.

    Any other reference is an error, since a tagfile cannot declare entities of
    its own.

    @param body What is between the `&` and the `;`.
    @param line The line the reference is on, named by the error.
*/
Expected<std::string>
expandedReference(std::string_view body, std::size_t line)
{
    Expected<std::string> result;
    if (std::optional<char> const named = namedEntity(body))
    {
        result = std::string(1, *named);
    }
    else if (!body.starts_with("#"))
    {
        result = Unexpected(formatError(
            "the entity reference \"&{};\" on line {} of a tagfile, "
            "where only the predefined ones and character references "
            "may appear", body, line));
    }
    else if (std::optional<std::string> character =
                 referencedCharacter(body.substr(1)))
    {
        result = *std::move(character);
    }
    else
    {
        result = Unexpected(formatError(
            "the character reference \"&{};\" on line {} of a tagfile, "
            "which is malformed or names no Unicode character", body, line));
    }
    return result;
}

} // (anon)

void
TagfileTokenizer::
skipSpace()
{
    while (!done() && isSpace(peek()))
    {
        advance();
    }
}

std::string_view
TagfileTokenizer::
takeName()
{
    std::size_t const start = pos_;
    while (!done() && isNameChar(peek()))
    {
        advance();
    }
    return in_.substr(start, pos_ - start);
}

Expected<void>
TagfileTokenizer::
skipUntil(std::string_view terminator)
{
    Expected<void> result;
    std::size_t const start = line_;
    while (!done() && !match(terminator))
    {
        advance();
    }
    if (done())
    {
        result = Unexpected(formatError(
            "no \"{}\" ends the markup on line {} of a tagfile",
            terminator, start));
    }
    else
    {
        skip(terminator.size());
    }
    return result;
}

/*  Skip the markup that carries no tagfile data.

    That is the declaration it opens with, and comments, which may
    appear between any two tags. A construct that would need more of XML
    than this reads is an error, since nothing generating a tagfile
    emits one.
*/
Expected<void>
TagfileTokenizer::
skipIgnorableMarkup()
{
    Expected<void> result;
    bool ignorable = true;
    while (ignorable && result.has_value())
    {
        if (match("<?"))
        {
            result = skipUntil("?>");
        }
        else if (match("<!--"))
        {
            skip(4);
            result = skipUntil("-->");
        }
        else if (match("<![CDATA["))
        {
            result = Unexpected(formatError(
                "a character data section on line {} of a tagfile", line_));
        }
        else if (match("<!"))
        {
            result = Unexpected(formatError(
                "a document type declaration on line {} of a tagfile",
                line_));
        }
        else
        {
            ignorable = false;
        }
    }
    return result;
}

// The one reference at the current position, expanded.
Expected<void>
TagfileTokenizer::
appendReference(std::string& out)
{
    Expected<void> result;
    // The length of the `&` and the name after it
    std::size_t length = 1;
    while (isReferenceChar(peek(length)))
    {
        ++length;
    }
    if (pos_ + length >= in_.size())
    {
        result = Unexpected(formatError(
            "an unterminated entity reference on line {} of a tagfile",
            line_));
    }
    else if (length == 1 || peek(length) != ';')
    {
        result = Unexpected(formatError(
            "a \"&\" that starts no entity reference on line {} of a tagfile",
            line_));
    }
    else
    {
        Expected<std::string> const text =
            expandedReference(in_.substr(pos_ + 1, length - 1), line_);
        if (text.has_value())
        {
            out += *text;
            skip(length + 1);
        }
        else
        {
            result = Unexpected(text.error());
        }
    }
    return result;
}

/*  Take a run of character data, expanding the references in it.

    The run ends at `stop` or at the end of the input, whichever comes
    first. The delimiter itself is left unread.
*/
Expected<std::string>
TagfileTokenizer::
takeCharacterData(char stop)
{
    std::string text;
    while (!done() && peek() != stop)
    {
        if (peek() == '&')
        {
            MRDOCS_TRY(appendReference(text));
        }
        else
        {
            text += peek();
            advance();
        }
    }
    return text;
}

// The text between two tags.
Expected<Token>
TagfileTokenizer::
takeText()
{
    Token token;
    token.kind = TokenKind::Text;
    MRDOCS_TRY(token.text, takeCharacterData('<'));
    return token;
}

/*  Take the value of an attribute, quoted with `"` or with `'`.

    References are expanded as in text, so `"a &lt; b"` gives `a < b`.
*/
Expected<std::string>
TagfileTokenizer::
takeAttributeValue()
{
    Expected<std::string> result;
    std::size_t const start = line_;
    char const quote = peek();
    if (quote != '"' && quote != '\'')
    {
        result = Unexpected(formatError(
            "an unquoted attribute value on line {} of a tagfile", line_));
    }
    else
    {
        advance();
        MRDOCS_TRY(std::string value, takeCharacterData(quote));
        if (done())
        {
            result = Unexpected(formatError(
                "an unterminated attribute value on line {} of a tagfile",
                start));
        }
        else
        {
            advance();
            result = std::move(value);
        }
    }
    return result;
}

// One `name="value"` pair.
Expected<Attribute>
TagfileTokenizer::
takeAttribute()
{
    Expected<Attribute> result;
    Attribute attribute;
    attribute.name = takeName();
    skipSpace();
    if (attribute.name.empty())
    {
        result = Unexpected(formatError(
            "a malformed attribute on line {} of a tagfile", line_));
    }
    else if (peek() != '=')
    {
        result = Unexpected(formatError(
            "an attribute without a value on line {} of a tagfile", line_));
    }
    else
    {
        advance();
        skipSpace();
        MRDOCS_TRY(attribute.value, takeAttributeValue());
        result = std::move(attribute);
    }
    return result;
}

/*  Take an opening tag, which is an empty element if it ends in `/>`.

    Only the attributes `kind`, `file` and `anchor` are kept, in
    `Token::kindAttribute`, `fileAttribute` and `anchorAttribute`; any
    other attribute is read and dropped.
*/
Expected<Token>
TagfileTokenizer::
takeOpenTag()
{
    Expected<Token> result;
    Token token;
    std::size_t const start = line_;
    token.kind = TokenKind::Open;
    token.name = takeName();
    bool complete = false;
    while (!complete && result.has_value())
    {
        skipSpace();
        if (done())
        {
            result = Unexpected(formatError(
                "an unterminated tag on line {} of a tagfile", start));
        }
        else if (peek() == '>')
        {
            advance();
            complete = true;
        }
        else if (peek() == '/' && peek(1) == '>')
        {
            skip(2);
            token.kind = TokenKind::Empty;
            complete = true;
        }
        else
        {
            MRDOCS_TRY(Attribute attribute, takeAttribute());
            if (attribute.name == "kind")
            {
                token.kindAttribute = std::move(attribute.value);
            }
            else if (attribute.name == "file")
            {
                token.fileAttribute = std::move(attribute.value);
            }
            else if (attribute.name == "anchor")
            {
                token.anchorAttribute = std::move(attribute.value);
            }
        }
    }
    if (complete)
    {
        result = std::move(token);
    }
    return result;
}

// A closing tag, positioned just after its `</`.
Expected<Token>
TagfileTokenizer::
takeCloseTag()
{
    Expected<Token> result;
    Token token;
    token.kind = TokenKind::Close;
    token.name = takeName();
    skipSpace();
    if (peek() != '>')
    {
        result = Unexpected(formatError(
            "a malformed closing tag on line {} of a tagfile", line_));
    }
    else
    {
        advance();
        result = std::move(token);
    }
    return result;
}

// A tag, positioned at its `<`.
Expected<Token>
TagfileTokenizer::
takeTag()
{
    Expected<Token> result;
    advance(); // `<`
    if (peek() == '/')
    {
        advance();
        result = takeCloseTag();
    }
    else if (!isNameStart(peek()))
    {
        result = Unexpected(formatError(
            "a malformed tag on line {} of a tagfile", line_));
    }
    else
    {
        result = takeOpenTag();
    }
    return result;
}

Expected<Token>
TagfileTokenizer::
next()
{
    Expected<Token> result;
    MRDOCS_TRY(skipIgnorableMarkup());
    if (done())
    {
        result = Token{};
    }
    else if (peek() == '<')
    {
        result = takeTag();
    }
    else
    {
        result = takeText();
    }
    return result;
}

} // mrdocs::detail::tagfile
