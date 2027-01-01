//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_TOKEN_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_TOKEN_HPP

#include "TokenKind.hpp"
#include <string>
#include <string_view>

namespace mrdocs::detail::tagfile {

/*  One piece of a tagfile, as `TagfileTokenizer::next` returns it.

    Which fields are set depends on `kind`: `name` and the three
    attributes for `Open` and `Empty`, `name` for `Close`, `text` for
    `Text`, and none for `End`. The tag `<enumvalue file="a.html"
    anchor="v1">` gives `name` "enumvalue", `fileAttribute` "a.html" and
    `anchorAttribute` "v1", and leaves `kindAttribute` empty. Text and
    attribute values come with their references expanded, so
    `a &lt; b` is stored as `a < b`.

    One type carries every construct a tagfile is made of, so a reader
    walks the whole file as one kind of value instead of a class per
    element. The readers in `TagfileParser.cpp` take the name and the kinds
    of a scope or a member from these fields, and `readElementText`
    reads the text of the elements that hold plain text.
*/
struct Token
{
    // Which of the five pieces this is, and with it which of the
    // fields below are set: `TokenKind::Open` for the `<compound
    // kind="class">` of `geom::polygon` in a tagfile
    TokenKind kind = TokenKind::End;

    // The name in the tag, a view into the text of the tagfile:
    // `compound` for `<compound kind="class">`, and `name` for `</name>`.
    // Empty for a `Text` token
    std::string_view name;

    // The `kind` attribute of the tag: `class` for the `<compound
    // kind="class">` above. Empty when the tag has no such attribute
    std::string kindAttribute;

    // The `file` attribute of the tag: `ns/derived.html` for
    // `<enumvalue file="ns/derived.html" anchor="v1">`, which is the
    // page the enumerator is documented on. Empty when the tag has none
    std::string fileAttribute;

    // The `anchor` attribute of the tag: `v1` for that `<enumvalue>`,
    // which is the place on that page. Empty when the tag has none
    std::string anchorAttribute;

    // The characters between two tags: `std::FILE` for the `Text`
    // token of `<name>std::FILE</name>`. Empty for a tag token
    std::string text;
};

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_TOKEN_HPP
