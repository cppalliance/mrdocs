//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEURL_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEURL_HPP

#include <cstddef>
#include <string>
#include <string_view>

namespace mrdocs::detail::tagfile {

/*  Return whether a base URL is a prefix to use as written.

    It starts with a name and a colon with no `//` after them, as
    `docs:geom:` does. `https://geom.example/` and `/libs/geom` are URLs.
*/
bool
isNonUrlPrefix(std::string_view baseUrl);

/*  Return the base URL of a documentation set, cleaned up as text.

    The cleanup drops every `.` segment and every `..` segment, except the
    `..` segments that lead a relative base URL, which are taken
    literally. An empty segment stays, and a `..` can drop it. A `/` is
    added at the end when there is none. The base URL is not resolved
    relative to anything.

    # Example
    @code{.cpp}
    std::string const root = normalizeBaseUrl("https://geom.example");
    assert(root == "https://geom.example/");
    std::string const up = normalizeBaseUrl("https://h/a/../b");
    assert(up == "https://h/b/");
    std::string const dot = normalizeBaseUrl("/libs/./geom");
    assert(dot == "/libs/geom/");
    std::string const relative = normalizeBaseUrl("../other/html");
    assert(relative == "../other/html/");
    std::string const mixed = normalizeBaseUrl("sub/../x");
    assert(mixed == "./x/");
    std::string const empty = normalizeBaseUrl("");
    assert(empty == "./");
    std::string const doubled = normalizeBaseUrl("https://h/a//b");
    assert(doubled == "https://h/a//b/");
    std::string const noScheme = normalizeBaseUrl("//cdn.example/a/../b");
    assert(noScheme == "//cdn.example/b/");
    std::string const noHost = normalizeBaseUrl("/a/..//b");
    assert(noHost == "/.//b/");
    @endcode

    A base URL that starts with `//` has a host and no scheme. A path that
    would start with `//` with no host before it gets `/.` in front, as
    `/a/..//b` does, so that it is not read as a host.

    A prefix that is not a URL, such as `docs:geom:`, and a base URL with
    a query or a fragment, stay as they are.

    `TagfileIndex::insert` normalizes the base URL of every tagfile it adds,
    and keeps the result for `makeTagfileUrl`.

    # Complexity
    O(n) in the length n of `baseUrl`: the segments are read once, and
    the result is built by appending them to a string.
*/
std::string
normalizeBaseUrl(std::string_view baseUrl);

/*  Return the text with the URL delimiters percent-encoded.

    Spaces, line breaks, quotes and `<>[]{}` become `%XX`, so the URL cannot
    end a line, an HTML attribute or an AsciiDoc macro. The scheme and
    host, such as `[::1]`, and the first `asWritten` characters are copied
    unchanged.
*/
std::string
withDelimitersEncoded(std::string_view text, std::size_t asWritten = 0);

/*  Return the URL of an entry, or of an anchor in it, under `baseUrl`.

    Exactly one separator stands between the parts, but a prefix that is
    not a URL gets no `/`: `docs:geom:polygon.html`.
*/
std::string
makeTagfileUrl(
    std::string_view baseUrl,
    std::string_view anchorFile,
    std::string_view anchor);

/*  Return true when a link to this anchor file leads inside the documentation set.

    Surrounding whitespace is ignored. An empty name, or one that
    `leavesDocumentationSet`, is not usable.
*/
bool
isUsableAnchorFile(std::string_view anchorFile);

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEURL_HPP
