//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_ATTRIBUTE_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_ATTRIBUTE_HPP

#include <string>
#include <string_view>

namespace mrdocs::detail::tagfile {

/*  One `name="value"` pair of a tag, as `TagfileTokenizer` reads it.

    Only `kind`, `file` and `anchor` are kept.
*/
struct Attribute
{
    // The attribute name, a view into the text of the tagfile: `kind` for
    // the pair above
    std::string_view name;

    // The attribute value: `class` for the pair above
    std::string value;
};

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILETOKENIZER_ATTRIBUTE_HPP
