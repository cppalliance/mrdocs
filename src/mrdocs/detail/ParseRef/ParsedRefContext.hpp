//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCONTEXT_HPP
#define MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCONTEXT_HPP


namespace mrdocs::detail {

/*  Where a part of a reference stands, which changes what its text means.

    The `A` of `long(A)` is the type of a parameter in `F<long(A)>` and a
    name in `f(long (A))`.
*/
struct ParsedRefContext
{
    /* Whether the text is in a template argument, at any depth. */
    bool InTemplateArgument = false;

    /* Whether the text is in a parameter of a list in no template argument.

       The list counts at any depth, so the `long` of `f(A<long>)` is in one. A
       `>=` ends a template argument list only there.
    */
    bool InParameter = false;
};

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_PARSEREF_PARSEDREFCONTEXT_HPP
