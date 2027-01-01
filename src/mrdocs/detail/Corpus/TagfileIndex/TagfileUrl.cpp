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
#include <vector>

namespace mrdocs::detail::tagfile {

namespace {

/*  Return whether a text starts with a URL scheme: a colon before any `/`, `?` or `#`, as in `javascript:`.
*/
bool
hasScheme(std::string_view text)
{
    std::size_t const colon = text.find(':');
    return colon != std::string_view::npos &&
        colon < text.find_first_of("/?#");
}

/*  Return whether an anchor file points outside the documentation set.

    Such a file has a scheme (`https://x`), starts with `/` or a backslash,
    which a browser reads as `/`, or starts with a control character, which
    a browser strips before reading the link.
*/
bool
leavesDocumentationSet(std::string_view anchorFile)
{
    unsigned char const first = static_cast<unsigned char>(anchorFile.front());
    return hasScheme(anchorFile) ||
        first == '/' ||
        first == '\\' ||
        first < 0x20 ||
        first == 0x7F;
}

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

bool
isNonUrlPrefix(std::string_view const baseUrl)
{
    std::size_t const colon = baseUrl.find(':');
    return hasScheme(baseUrl) &&
        colon != 0 &&
        !baseUrl.substr(colon + 1).starts_with("//");
}

std::string
normalizeBaseUrl(std::string_view const baseUrl)
{
    if (baseUrl.empty())
    {
        return "./";
    }
    if (isNonUrlPrefix(baseUrl) ||
        baseUrl.find_first_of("?#") != std::string_view::npos)
    {
        return std::string(baseUrl);
    }

    // The scheme and the host are kept as they are
    std::string_view const prefix =
        baseUrl.substr(0, authorityEnd(baseUrl));
    std::string_view path = baseUrl.substr(prefix.size());
    bool const rooted = !prefix.empty() || path.starts_with('/');
    if (path.starts_with('/'))
    {
        path.remove_prefix(1);
    }

    // An empty segment is a segment like any other, as in `a//b`, and a
    // final `/` ends the segment before it
    std::vector<std::string_view> segments;
    while (!path.empty())
    {
        std::size_t const slash = path.find('/');
        std::string_view const segment = path.substr(0, slash);
        path = slash == std::string_view::npos
            ? std::string_view() : path.substr(slash + 1);
        if (segment == ".")
        {
            continue;
        }
        if (segment != "..")
        {
            segments.push_back(segment);
        }
        else if (!segments.empty() && segments.back() != "..")
        {
            segments.pop_back();
        }
        else if (!rooted)
        {
            segments.push_back(segment);
        }
    }

    std::string result(prefix);
    if (rooted)
    {
        result += '/';
        // A path that starts with `//` and follows no host would be read
        // as a host
        if (prefix.empty() && !segments.empty() && segments.front().empty())
        {
            result += "./";
        }
    }
    else if (prefix.empty() &&
        (segments.empty() || segments.front() != ".."))
    {
        // A relative base URL that does not climb out keeps a `./`, so
        // that it reads as a relative link in every generator
        result = "./";
    }
    for (std::string_view const segment: segments)
    {
        result += segment;
        result += '/';
    }
    return result;
}

std::string
withDelimitersEncoded(
    std::string_view const text,
    std::size_t const asWritten)
{
    static constexpr std::string_view delimiters = " \"<>[]{}\t\n\r";

    // The scheme and the host are left as they are, so the brackets of an
    // IPv6 host stay
    std::size_t const keptEnd = std::min(
        std::max(authorityEnd(text), asWritten), text.size());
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

    // A configured base URL may or may not end with a slash, while an
    // anchor file read from a tagfile never begins with one. Under an
    // empty base URL the anchor file follows `./`, so it stays a path
    // relative to the documentation set whatever characters it starts
    // with. A prefix that is not a URL takes the anchor file as it is.
    if (!isNonUrlPrefix(url))
    {
        if (url.empty())
        {
            url = "./";
        }
        else if (!url.ends_with('/'))
        {
            url += '/';
        }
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
    std::string_view const trimmed = trim(anchorFile);
    return !trimmed.empty() && !leavesDocumentationSet(trimmed);
}

} // mrdocs::detail::tagfile
