//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_ISAMBIGUOUSWITHINLINEMEMBER_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_ISAMBIGUOUSWITHINLINEMEMBER_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol.hpp>

namespace mrdocs::detail {

/*  Return whether a member of an inline namespace makes a name ambiguous.

    # Example
    @code{.cpp}
    namespace lib {
    inline namespace v2
    {
        void draw(int);
        struct shape;
        using count = int;
    }
    void draw(int);
    void draw(char const*);
    using shape = v2::shape;
    using count = int;
    }
    @endcode

    A call `lib::draw(1)` does not compile, because C++ finds two functions with the
    same parameters.

    # Members that share a name
    Two members with one name are not ambiguous when they are:

    @li Overloads, such as `v2::draw(int)` and `draw(char const*)`.
    @li A type and an alias of it, such as `v2::shape` and the `shape` of `lib`.
    @li Two aliases of one type, such as the `count` of `v2` and the one of
        `lib`.

    A using-declaration is never reported, since it can name a symbol that
    the corpus does not have.

    @param corpus The corpus with both members.
    @param inlineMember The member of the inline namespace, such as the `draw`
    of `v2`.
    @param other A symbol with the same name. It is a member of `lib` or of
    another inline namespace in `lib`.
*/
bool
isAmbiguousWithInlineMember(
    Corpus const& corpus, Symbol const& inlineMember, Symbol const& other);

} // mrdocs::detail

#endif // MRDOCS_LIB_METADATA_FINALIZERS_DETAIL_ISAMBIGUOUSWITHINLINEMEMBER_HPP
