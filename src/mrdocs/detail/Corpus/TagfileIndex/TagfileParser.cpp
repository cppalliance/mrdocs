//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "TagfileParser.hpp"
#include "TagfileElements.hpp"
#include "TagfileTokenizer.hpp"
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <algorithm>
#include <utility>

namespace mrdocs::detail::tagfile {

namespace {

/*  Return true when a compound of this kind documents a symbol, as a `struct` does and a `page` does not.
*/
bool
isRecordedKind(std::string_view kind)
{
    return isOneOf(
        kind, {"namespace", "class", "struct", "union", "concept"});
}

/*  Return the text directly inside an element, with nested elements
    skipped.

    # Example
    @code{.cpp}
    TagfileTokenizer tokenizer("<type>const <ref>widget</ref> &amp;</type>");
    Expected<Token> const open = tokenizer.next();
    Expected<std::string> const text = readLooseText(tokenizer, "type");
    assert(*text == "const  &"); // without the text of `<ref>`
    @endcode

    Doxygen nests elements inside `<type>`, `<arglist>`, `<base>` and
    `<templarg>`, whereas `readElementText` rejects a nested element.
*/
Expected<std::string>
readLooseText(TagfileTokenizer& tokenizer, std::string_view element)
{
    std::string text;
    bool open = true;
    while (open)
    {
        MRDOCS_TRY(Token token, tokenizer.next());
        if (token.kind == TokenKind::Text)
        {
            text += token.text;
        }
        else if (token.kind == TokenKind::Open)
        {
            MRDOCS_TRY(skipElement(tokenizer, token.name));
        }
        else if (token.kind == TokenKind::Close && token.name == element)
        {
            open = false;
        }
        else if (token.kind == TokenKind::Close)
        {
            return Unexpected(closedOutOfTurn(
                token.name, element, tokenizer.line()));
        }
        else if (token.kind == TokenKind::End)
        {
            return Unexpected(leftOpen(element, tokenizer.line()));
        }
    }
    return text;
}

/*  Return the field of a `TagfileMember` that an element of this name holds,
    or null.
*/
std::string TagfileMember::*
memberField(std::string_view element)
{
    using Field = std::pair<std::string_view, std::string TagfileMember::*>;
    static constexpr Field fields[] = {
        {"name", &TagfileMember::name},
        {"anchorfile", &TagfileMember::anchorFile},
        {"anchor", &TagfileMember::anchor},
        {"type", &TagfileMember::type},
        {"arglist", &TagfileMember::arglist}
    };
    Field const* const entry =
        std::ranges::find(fields, element, &Field::first);
    return entry != std::ranges::end(fields) ? entry->second : nullptr;
}

/*  Read one `<member>` element into a `TagfileMember`.

    The fields read are the `kind` attribute, the text of its `<name>`,
    `<anchorfile>`, `<anchor>`, `<type>` and `<arglist>` children, and one
    `TagfileEnumerator` per `<enumvalue>` child, with that child's `file` and
    `anchor` attributes and its text.

    An element the reader has no use for, such as `<docanchor>`, is
    skipped whole, so a tagfile may carry it at no cost.
*/
Expected<TagfileMember>
readMember(TagfileTokenizer& tokenizer, Token const& open)
{
    TagfileMember member;
    member.kind = open.kindAttribute;
    MRDOCS_TRY(readChildren(tokenizer, "member",
        [&](Token const& token) -> Expected<bool>
        {
            std::string TagfileMember::* const field = memberField(token.name);
            if (field)
            {
                bool const loose =
                    field == &TagfileMember::type || field == &TagfileMember::arglist;
                MRDOCS_TRY(member.*field, loose
                    ? readLooseText(tokenizer, token.name)
                    : readElementText(tokenizer, token.name));
            }
            else if (token.name == "enumvalue")
            {
                TagfileEnumerator enumerator;
                enumerator.file = token.fileAttribute;
                enumerator.anchor = token.anchorAttribute;
                MRDOCS_TRY(enumerator.name,
                    readElementText(tokenizer, token.name));
                member.enumerators.push_back(std::move(enumerator));
            }
            return field != nullptr || token.name == "enumvalue";
        }));
    return member;
}

/*  Append the text of a child element to `list`.

    With `loose` set, the element may hold elements of its own, which are
    skipped, as in `<base>` and `<templarg>`.
*/
Expected<void>
readListed(
    TagfileTokenizer& tokenizer,
    Token const& token,
    std::vector<std::string>& list,
    bool loose)
{
    MRDOCS_TRY(std::string text, loose
        ? readLooseText(tokenizer, token.name)
        : readElementText(tokenizer, token.name));
    list.push_back(std::move(text));
    return {};
}

/*  Read one `<compound>` element into a `TagfileCompound`.

    The fields read are the `kind` attribute, the text of its `<name>` and
    `<filename>` children, the text of each `<namespace>` and `<class>`
    child, and its `<member>`, `<base>` and `<templarg>` children, which
    are kept only at `TagfileCompoundDetail::Full`. `isNamespace` is true when
    `kind` is "namespace".

    With `TagfileCompoundDetail::Names`, `members`, `bases` and
    `templateParameters` stay empty. A `<member>` that the full reading
    rejects, such as one with a `<name>` that holds an element, is rejected
    too.
*/
Expected<TagfileCompound>
readCompound(TagfileTokenizer& tokenizer, Token const& open, TagfileCompoundDetail const detail)
{
    bool const full = detail == TagfileCompoundDetail::Full;
    TagfileCompound compound;
    compound.kind = open.kindAttribute;
    compound.isNamespace = open.kindAttribute == "namespace";
    MRDOCS_TRY(readChildren(tokenizer, "compound",
        [&](Token const& token) -> Expected<bool>
        {
            bool handled = true;
            if (token.name == "name")
            {
                MRDOCS_TRY(compound.name,
                    readElementText(tokenizer, token.name));
            }
            else if (token.name == "filename")
            {
                MRDOCS_TRY(compound.fileName,
                    readElementText(tokenizer, token.name));
            }
            else if (token.name == "member")
            {
                // A member is read at every detail, so a reading at
                // `TagfileCompoundDetail::Names` stops at the errors the full
                // reading would stop at
                MRDOCS_TRY(TagfileMember member, readMember(tokenizer, token));
                if (full)
                {
                    compound.members.push_back(std::move(member));
                }
            }
            else if (token.name == "namespace")
            {
                MRDOCS_TRY(readListed(tokenizer, token, compound.namespaces, false));
            }
            else if (token.name == "class")
            {
                MRDOCS_TRY(readListed(tokenizer, token, compound.classes, false));
            }
            else if (token.name == "base")
            {
                MRDOCS_TRY(readListed(tokenizer, token, compound.bases, true));
            }
            else if (token.name == "templarg")
            {
                MRDOCS_TRY(readListed(
                    tokenizer, token, compound.templateParameters, true));
            }
            else
            {
                handled = false;
            }
            return handled;
        }));
    if (!full)
    {
        compound.bases.clear();
        compound.templateParameters.clear();
    }
    return compound;
}

/*  Return true when a token opens a root element with anything inside it.

    A file with no root element at all is rejected: it is what a failed
    download leaves, not a tagfile that documents nothing.

    An empty tagfile documents nothing on purpose, while a truncated download
    must not pass for one, so any other first token is an error that names the
    line.

    @param token The token.
    @param line The line the tokenizer is on after reading it.
*/
Expected<bool>
opensRootElement(Token const& token, std::size_t line)
{
    Expected<bool> result = false;
    if (token.kind == TokenKind::Text)
    {
        result = Unexpected(formatError(
            "text where a tagfile begins, on line {}", line));
    }
    else if (token.kind == TokenKind::End)
    {
        result = Unexpected(formatError(
            "a tagfile with no root element, ending on line {}", line));
    }
    else if (token.kind == TokenKind::Close)
    {
        result = Unexpected(formatError(
            "a closing tag where a tagfile begins, on line {}", line));
    }
    else if (token.name != "tagfile")
    {
        result = Unexpected(formatError(
            "\"{}\" where a tagfile begins, on line {}", token.name, line));
    }
    else
    {
        result = token.kind == TokenKind::Open;
    }
    return result;
}

/*  Return the contents without the byte order mark an editor may put
    first.
*/
std::string_view
withoutByteOrderMark(std::string_view contents)
{
    std::string_view const bom = "\xEF\xBB\xBF";
    return contents.starts_with(bom) ? contents.substr(bom.size()) : contents;
}

/*  Move the tokenizer past the opening tag of the root element, skipping whitespace before it.

    Another first element is rejected, since a failed download leaves a
    document that is no tagfile.

    @return Whether there is anything inside it: `<tagfile/>` documents
    nothing.
*/
Expected<bool>
enterTagfileElement(TagfileTokenizer& tokenizer)
{
    Expected<bool> result = false;
    bool looking = true;
    while (looking && result.has_value())
    {
        MRDOCS_TRY(Token token, tokenizer.next());
        looking = token.kind == TokenKind::Text && isWhitespace(token.text);
        if (!looking)
        {
            result = opensRootElement(token, tokenizer.line());
        }
    }
    return result;
}

/*  After the root element closes only whitespace, comments and a
    processing instruction may follow.

    A file that was cut short or has trailing content is rejected rather than
    read as far as it goes.
*/
Expected<void>
readToEnd(TagfileTokenizer& tokenizer)
{
    Expected<void> result;
    bool more = true;
    while (more && result.has_value())
    {
        MRDOCS_TRY(Token const token, tokenizer.next());
        more = token.kind != TokenKind::End;
        if (more &&
            !(token.kind == TokenKind::Text && isWhitespace(token.text)))
        {
            result = Unexpected(formatError(
                "unexpected content after the root element on line {} "
                "of a tagfile", tokenizer.line()));
        }
    }
    return result;
}

/*  Walk a tagfile and hand each compound to `visit`.

    `forEachCompound` hands the walk to it: it finds the
    `tagfile` root, reads each `<compound>` that a reference can name, or
    a `file`, and hands it to `visit`, then checks that nothing follows
    the root.

    # Example
    @code{.cpp}
    TagfileTokenizer tokenizer(
        "<tagfile>"
        "<compound kind=\"namespace\"><name>lib</name></compound>"
        "<compound kind=\"page\"><name>index</name></compound>"
        "</tagfile>");
    std::vector<std::string> names;
    Expected<void> const read = visitCompounds(
        tokenizer, TagfileCompoundDetail::Full,
        [&](TagfileCompound&& compound) { names.push_back(compound.name); });
    assert(names == std::vector<std::string>{"lib"}); // no page
    @endcode

    # Complexity
    O(n) in the length n of the tagfile: the tokenizer reads it once, and
    each compound is moved to `visit`.
*/
Expected<void>
visitCompounds(
    TagfileTokenizer& tokenizer,
    TagfileCompoundDetail const detail,
    std::function<void(TagfileCompound&&)> const& visit)
{
    MRDOCS_TRY(bool const inTagfile, enterTagfileElement(tokenizer));
    if (!inTagfile)
    {
        return readToEnd(tokenizer);
    }
    MRDOCS_TRY(readChildren(tokenizer, "tagfile",
        [&](Token const& token) -> Expected<bool>
        {
            // A file compound is read for its members. Any other
            // compound of a kind no reference can name, such as a
            // page or a group, is skipped whole.
            bool const isFile = token.kindAttribute == "file";
            bool const handled =
                token.name == "compound" &&
                (isFile || isRecordedKind(token.kindAttribute));
            if (handled)
            {
                MRDOCS_TRY(TagfileCompound compound,
                    readCompound(tokenizer, token, detail));
                if (isFile)
                {
                    // A file is no symbol, and its members are
                    // those of the nameless global namespace.
                    compound.name.clear();
                }
                visit(std::move(compound));
            }
            return handled;
        }));
    return readToEnd(tokenizer);
}

} // (anon)

Expected<void>
forEachCompound(
    std::string_view contents,
    TagfileCompoundDetail const detail,
    std::function<void(TagfileCompound&&)> const& visit)
{
    TagfileTokenizer tokenizer(withoutByteOrderMark(contents));
    return visitCompounds(tokenizer, detail, visit);
}

} // mrdocs::detail::tagfile
