//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_HPP

// The tokenizer of tagfiles. It reads only tagfiles and is no general XML
// reader: it knows the small, machine-generated subset of XML they are
// written in. Each of these is an error:
//
// - a document type declaration, or any other `<!` that opens no comment;
// - a character data section, `<![CDATA[`;
// - an entity reference other than `&lt;`, `&gt;`, `&amp;`, `&quot;`,
//   `&apos;` and the character references;
// - a character reference to a control other than a tab or a line break,
//   or to no Unicode character;
// - a `&` that starts no reference;
// - an attribute without a value, or with an unquoted one;
// - a tag whose name does not start with an ASCII letter, `_` or `:`.
//
// The `<?xml ...?>` declaration is skipped, so an encoding it names is not
// applied.

#include "TagfileTokenizer/Attribute.hpp"
#include "TagfileTokenizer/Token.hpp"
#include "TagfileTokenizer/TokenKind.hpp"
#include <mrdocs/Support/Error/Expected.hpp>
#include <cstddef>
#include <string>
#include <string_view>

namespace mrdocs::detail::tagfile {

/*  A tokenizer over the constructs a tagfile is written with.

    It counts lines as it goes, so that an error in a malformed tagfile
    can name the line where reading failed.

    It reads a text held in memory, the whole of a tagfile, and the names
    of its tokens are views into that text.

    # Example
    @code{.cpp}
    TagfileTokenizer tokenizer("<tagfile><compound kind=\"class\"/>");
    Expected<Token> const first = tokenizer.next();
    Token const& firstToken = first.value();
    assert(firstToken.kind == TokenKind::Open);
    assert(firstToken.name == "tagfile");
    @endcode

    # Reading of a token
    The docs of the private members follow these three calls:
    @code{.cpp}
    TagfileTokenizer tokenizer(
        "<!-- a note --><compound kind=\"class\">a &lt; b</compound>");
    Expected<Token> const open = tokenizer.next();
    assert(open->name == "compound");
    assert(open->kindAttribute == "class");
    Expected<Token> const text = tokenizer.next();
    assert(text->text == "a < b");
    Expected<Token> const close = tokenizer.next();
    assert(close->kind == TokenKind::Close);
    @endcode
    1. The first call moves past the comment with `skipIgnorableMarkup`.
       `takeTag` then finds a `<` with no `/` after it, so `takeOpenTag`
       reads the tag.
    2. The second call finds no `<`, so `takeText` reads up to the next one.
    3. The third call finds `</`, so `takeTag` calls `takeCloseTag`.

    Everything that reads a tagfile goes through one of these:
    `readChildren`, `readElementText` and `skipElement`
    (TagfileElements.hpp) walk an element with it, and `forEachCompound`
    (TagfileParser.hpp) builds one over the contents of a tagfile.
*/
class TagfileTokenizer
{
    // The whole text: `"<tagfile/>"` for
    // `TagfileTokenizer tokenizer("<tagfile/>")`
    std::string_view in_;

    // The index in `in_` of the next character to read: `1` once the
    // `<` of `"<tagfile/>"` has been read
    std::size_t pos_ = 0;

    // The line of that character, from 1; what `line()` returns: `2`
    // for `"\n{\"a\": 1}"` by the time the `{` is reached, which is the
    // line the error for that text names
    std::size_t line_ = 1;

public:
    // Read a text held in memory, which has to outlive the tokenizer and
    // the names of the tokens it gives
    explicit
    TagfileTokenizer(std::string_view in)
        : in_(in)
    {
    }

    // A tokenizer holds the position in the text, which every reader of
    // the text shares, so it is not copied
    TagfileTokenizer(TagfileTokenizer const&) = delete;
    TagfileTokenizer& operator=(TagfileTokenizer const&) = delete;

    /*  Return the line the tokenizer is on, counting from 1.

        A line break written as `&#10;` is text and counts no line.
    */
    std::size_t
    line() const noexcept
    {
        return line_;
    }

    /*  Return the next token, skipping any comments and the `<?xml ...?>` declaration before it.

        At the end it returns a token of kind `End`, on every later call too. A
        malformed construct gives an error that names its line.
    */
    Expected<Token>
    next();

private:
    /*  Return true when the input has no character left.
    */
    bool
    done() const noexcept
    {
        return pos_ >= in_.size();
    }

    /*  Return the character `ahead` places from the position, or `\0` past
        the end.
    */
    char
    peek(std::size_t ahead = 0) const noexcept
    {
        return pos_ + ahead < in_.size() ? in_[pos_ + ahead] : '\0';
    }

    /*  Move one character on, counting the line when it is a line
        break.
    */
    void
    advance()
    {
        if (peek() == '\n')
        {
            ++line_;
        }
        ++pos_;
    }

    /*  Return true when the text at the position starts with `s`.
    */
    bool
    match(std::string_view s) const noexcept
    {
        return in_.substr(pos_).starts_with(s);
    }

    /*  Move `n` characters on, or to the end of the input if it is
        nearer.
    */
    void
    skip(std::size_t n)
    {
        while (n-- != 0 && !done())
        {
            advance();
        }
    }

    /*  Move past spaces, tabs and line breaks.
    */
    void
    skipSpace();

    /*  Return the name at the position: `compound` in `<compound kind="class">`.

        It is a view into the text.
    */
    std::string_view
    takeName();

    /*  Move past the next `terminator`, or fail when the input ends
        first.
    */
    Expected<void>
    skipUntil(std::string_view terminator);

    /*  Move past the declaration and the comments at the position.

        The declaration ends at `?>` and a comment at `-->`. A character data
        section and a document type declaration are errors, since nothing that
        generates a tagfile writes one.

        Neither a declaration nor a comment says anything about the symbols, so
        neither reaches a `Token`.
    */
    Expected<void>
    skipIgnorableMarkup();

    /*  Expand the reference at the position, such as `&amp;` or
        `&#x41;`, onto the end of `out`, and move past it.

        The name of a reference holds letters, digits and `#`, and the `;` has
        to follow it, so the `&` of `a & b` is an error.
    */
    Expected<void>
    appendReference(std::string& out);

    /*  Read up to `stop`, which is left unread, expanding references: `a &lt; b` gives `a < b`.
    */
    Expected<std::string>
    takeCharacterData(char stop);

    /*  Read the text before the next tag as a `Text` token.
    */
    Expected<Token>
    takeText();

    /*  Read a quoted value, such as `"cpp/io/c/FILE"`, without its
        quotes.

        The quotes are `"` or `'`, and a value with no quote is an error.
        References are expanded, as in the text of an element.
    */
    Expected<std::string>
    takeAttributeValue();

    /*  Read `name="value"`.

        A name with no `=` after it is an error.
    */
    Expected<Attribute>
    takeAttribute();

    /*  Read what follows the `<` of an opening or empty tag.

        Only the attributes `kind`, `file` and `anchor` are kept, in
        `Token::kindAttribute`, `fileAttribute` and `anchorAttribute`. Any
        other is read and dropped.
    */
    Expected<Token>
    takeOpenTag();

    /*  Read what follows the `</` of a closing tag.
    */
    Expected<Token>
    takeCloseTag();

    /*  Read the tag at the position, whatever its kind.
    */
    Expected<Token>
    takeTag();
};

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_HPP
