//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_TOKENKIND_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_TOKENKIND_HPP


namespace mrdocs::detail::tagfile {

/*  The kinds of piece `TagfileTokenizer::next` hands back.

    `<name>std::FILE</name>` gives `Open`, `Text` and `Close`, and
    `<filename/>` gives `Empty`. The whitespace between two tags comes back
    as `Text` too.
*/
enum class TokenKind
{
    /*  An element that opens here and is closed by a separate closing
        tag, as `<compound kind="class">` is.

        # Example
        `next()` gives `Open` for the `<name>` of
        `<name>std::FILE</name>`.

        It is what tells a reader that a level of nesting begins here
        and that the matching `Close` is still to come, so an element
        the reader has no use for can be handed to `skipElement` whole.
    */
    Open,

    /*  The closing tag of an element, as `</compound>` is.

        # Example
        `next()` gives `Close` with name `compound` for `</compound>`.

        It is what ends an element, and its `name` is what a reader
        compares with the element it is inside, as `readChildren` and
        `readElementText` do, to tell the close of their own element
        from a close out of turn.
    */
    Close,

    /*  An element that both opens and closes here, as `<filename/>` is.

        # Example
        `next()` gives `Empty` with name `filename` for `<filename/>`.

        It is what tells a reader that there is no closing tag to wait
        for, so `readChildren` passes one over without handing it to the
        callback it walks with.
    */
    Empty,

    /*  The characters between two tags, as the `std::FILE` of
        `<name>std::FILE</name>` is.

        # Example
        For `<name>std::FILE</name>`, the call after the one that gives
        the `<name>` token gives `Text` with `text` `std::FILE`.

        It is what carries the names, the anchor files and the
        whitespace of a tagfile, none of which is written as a tag of
        its own. `readElementText` keeps it; `readChildren` ignores it.
    */
    Text,

    /*  Nothing left: the end of the tagfile.

        # Example
        After the `<tagfile/>` of `"<tagfile/>"` has been read, `next()`
        gives `End`, and it keeps giving `End` on every later call.

        It is what ends a walk over the elements, and a reader reports
        it as an element left open rather than as a close: the tagfile
        stopped where the element did not.
    */
    End
};

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_TOKENKIND_HPP
