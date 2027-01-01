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

#include <string>
#include <string_view>

namespace mrdocs::detail::tagfile {

/*  Return the text with the URL delimiters percent-encoded.

    Spaces, line breaks, quotes and `<>[]{}` become `%XX`, so the URL cannot
    end a line, an HTML attribute or an AsciiDoc macro. The scheme and
    host, such as `[::1]`, are copied unchanged.
*/
std::string
withDelimitersEncoded(std::string_view text);

/*  Return the URL of an entry, or of an anchor in it, under `baseUrl`.

    Exactly one separator stands between the parts.
*/
std::string
makeTagfileUrl(
    std::string_view baseUrl,
    std::string_view anchorFile,
    std::string_view anchor);

/*  Return true when the text names an anchor file.

    Surrounding whitespace is ignored, so a text with nothing else names none.
*/
bool
isUsableAnchorFile(std::string_view anchorFile);

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEURL_HPP
