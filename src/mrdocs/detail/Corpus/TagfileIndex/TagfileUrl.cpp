//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "TagfileUrl.hpp"
#include <mrdocs/Support/String/String.hpp>
#include <algorithm>
#include <format>

namespace mrdocs::detail::tagfile {

namespace {

/*  Return the length of the scheme and host a URL starts with.

    A URL has a host after `://`, or after a `//` it starts with. The host
    ends at the next `/`, or with the text.

    # Example
    @code{.cpp}
    std::size_t const scheme = authorityEnd("https://h/a");
    assert(scheme == 9); // `https://h`
    std::size_t const relative = authorityEnd("//cdn.example/geom");
    assert(relative == 13); // `//cdn.example`
    std::size_t const path = authorityEnd("/libs/geom");
    assert(path == 0);
    @endcode
*/
std::size_t
authorityEnd(std::string_view url)
{
    std::size_t hostStart = std::string_view::npos;
    if (url.starts_with("//"))
    {
        hostStart = 2;
    }
    else if (std::size_t const authority = url.find("://");
        authority != std::string_view::npos &&
        authority < url.find('/'))
    {
        hostStart = authority + 3;
    }
    std::size_t result = 0;
    if (hostStart != std::string_view::npos)
    {
        result = std::min(url.find('/', hostStart), url.size());
    }
    return result;
}

} // (anon)

std::string
withDelimitersEncoded(std::string_view const text)
{
    static constexpr std::string_view delimiters = " \"<>[]{}\t\n\r";

    // The scheme and the host are left as they are, so the brackets of an
    // IPv6 host stay
    std::size_t const keptEnd = authorityEnd(text);
    std::string result(text.substr(0, keptEnd));
    for (char const c: text.substr(keptEnd))
    {
        if (delimiters.find(c) != std::string_view::npos)
        {
            result += std::format("%{:02X}", static_cast<unsigned char>(c));
        }
        else
        {
            result += c;
        }
    }
    return result;
}

std::string
makeTagfileUrl(
    std::string_view baseUrl,
    std::string_view anchorFile,
    std::string_view anchor)
{
    std::string url(baseUrl);

    // A configured base URL may or may not end with a slash
    if (!url.empty() && !url.ends_with('/'))
    {
        url += '/';
    }
    url += anchorFile;
    if (!anchor.empty())
    {
        url += '#';
        url += anchor;
    }
    return url;
}

bool
isUsableAnchorFile(std::string_view const anchorFile)
{
    return !trim(anchorFile).empty();
}

} // mrdocs::detail::tagfile
