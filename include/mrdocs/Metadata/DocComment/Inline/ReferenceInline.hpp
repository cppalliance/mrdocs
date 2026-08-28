//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_DOCCOMMENT_INLINE_REFERENCEINLINE_HPP
#define MRDOCS_API_METADATA_DOCCOMMENT_INLINE_REFERENCEINLINE_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Metadata/DocComment/Inline/TextInline.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <string>

namespace mrdocs::doc {

/** A reference to a symbol.

    Syntax:

    @code
    @ref target "label"
    @endcode
*/
struct MRDOCS_VISIBLE ReferenceInline final
    : InlineCommonBase<InlineKind::Reference>
{
    /** Display text of the reference.
    */
    std::string literal;
    /** Symbol being referenced.
    */
    SymbolID id = SymbolID::invalid;
    /** Where the symbol is documented, when that's in another documentation set.

        Set when the reference names no symbol in this corpus and a
        tagfile says where it is documented, which leaves @ref id
        invalid. Empty for a symbol of this corpus.

        It is the location configured for the tagfile, as in Doxygen,
        joined with the page: a URL, a path starting with `/`, or a path
        relative to the output directory, which a page further down has
        to climb out of. The bundled templates do that with the
        `external_href` helper.
    */
    std::string href;

    /** Construct a reference with optional display text.
    */
    explicit ReferenceInline(std::string str = {}) noexcept
        : literal(std::move(str))
    {}

};

MRDOCS_DESCRIBE_STRUCT(
    ReferenceInline,
    (InlineCommonBase<InlineKind::Reference>),
    (literal, id, href)
)

} // mrdocs::doc

#endif // MRDOCS_API_METADATA_DOCCOMMENT_INLINE_REFERENCEINLINE_HPP
