//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_GENERATORS_HBS_VISITORHELPERS_HPP
#define MRDOCS_LIB_GENERATORS_HBS_VISITORHELPERS_HPP

#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <functional>
#include <optional>

namespace mrdocs::hbs {

/** Find the Info with the URL that a link to `I` uses, or null.

    A page can link to a symbol that @ref shouldGenerate rejects. A
    specialization `box<int>` with no page gives the primary template
    `box`, and a member gives the same member of it. Any other Info type
    gives nullptr.
*/
MRDOCS_DECL
Symbol const*
findPrimaryURLInfo(Corpus const& c, Config const& config, Symbol const& I);

/** Return true when the page of a symbol is the page of a member `I`.

    Both have the same name and kind, or `page` is the overload set of the
    name and `I` a function, because which overload an instantiated
    function comes from is not recorded. The set `box::f` is the page of
    `box<char>::f`, and the class `box` is not.

    @param page The symbol with a page.
    @param I The member to link to.
*/
MRDOCS_DECL
bool
isPageOfMember(Symbol const& page, Symbol const& I);

/** Find the enclosing record or enum with the page that holds `I`.

    A namespace is not an enclosing page. This is the last resort for a
    member with no page of its own, after the primary template and the
    tagfiles. It returns nullptr when there is none.

    A member of an implicit instantiation is documented under the same
    member of the specialization the instantiation comes from, when that
    specialization has a page and a member that `isPageOfMember` accepts,
    and under the page of the specialization otherwise.

    # Example
    For the member `inner` of the instantiation `lib::box<int*>`, where the
    parent has no page, the result is nullptr rather than a page that
    documents it, when the project excludes `lib::**` and the class is known
    only from a tagfile:
    @code{.cpp}
    namespace lib {
    template<class T>
    struct box
    {
        struct inner {};
    };

    template<class T>
    struct box<T*>
    {
        struct inner {};
    };
    }
    @endcode
    the partial specialization `lib::box<T*>` the instantiation comes from,
    and its `inner`, are dependencies that no lookup accepts, and the URL a
    link to the member takes comes from that tagfile instead.

    @param instantiationSource The template an implicit instantiation comes
    from, as @ref Corpus::getTemplate gives it. A template with a page gives
    the same member of it, or its own page when it has no such member. When
    it gives nothing, or a template with no page, the page of the primary
    template is used and no member is looked for. With no function (the
    default), or a parent that is no instantiation it can answer, the same
    member of the primary template is used when it has a page.
*/
MRDOCS_DECL
Symbol const*
findEnclosingURLInfo(
    Corpus const& c,
    Config const& config,
    Symbol const& I,
    std::function<Optional<Symbol const&>(Symbol const&)> const&
        instantiationSource = {});

} // mrdocs::hbs

#endif
