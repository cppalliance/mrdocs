//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_REPLACEALIASES_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_REPLACEALIASES_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Type.hpp>

namespace mrdocs::detail {

/*  Replace every alias in a type with the type it names.

    # Example
    @code{.cpp}
    template <class T> struct box {};
    template <class T> using boxed = box<T>;
    using I = int;
    void f(boxed<I> (*)(I));
    @endcode

    The type of the parameter becomes `box<int> (*)(int)`.

    # Aliases that stay
    An alias template stays when its type cannot be written with the
    arguments:

    @code{.cpp}
    template <class T> struct holder { using type = T; };
    template <class T> using member = typename T::type;
    void g(member<holder<int>>);
    @endcode

    C++ reads the parameter of `g` as `int`. The corpus has only the text of
    `typename T::type`, so the type stays `member<holder<int>>`.

    @param corpus The corpus with the aliases.
    @param type The type to change.
*/
void
replaceAliases(Corpus const& corpus, Polymorphic<Type>& type);

} // mrdocs::detail

#endif // MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_REPLACEALIASES_HPP
