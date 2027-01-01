//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_TEMPLATESIGNATURE_HPP
#define MRDOCS_API_DETAIL_CORPUS_TEMPLATESIGNATURE_HPP

#include <mrdocs/Metadata/Template.hpp>
#include <cstddef>
#include <memory>
#include <span>

namespace mrdocs {

struct Symbol;

namespace detail {

/** The template parameters and arguments of a symbol or of a tagfile entry.

    @code{.cpp}
    template <class T> struct box;
    template <class T> struct box<T*>;
    template <> struct box<char>;
    void draw(box<int>);
    @endcode

    | Declaration            | `params` | `args` | `primary` | `implicit` |
    |------------------------|----------|--------|-----------|------------|
    | `box`                  | `T`      |        | false     | false      |
    | `box<T*>`              | `T`      | `T*`   | true      | false      |
    | `box<char>`            |          | `char` | true      | false      |
    | `box<int>`, only used  |          | `int`  | true      | true       |
*/
struct TemplateSignature
{
    /** Whether the declaration is a template or a specialization.
    */
    bool present = false;

    /** The template arguments, which are empty for `box` and for `box<>`.
    */
    std::span<Polymorphic<TArg> const> args;

    /** The template parameters, which are empty for an explicit specialization.
    */
    std::span<Polymorphic<TParam> const> params;

    /** Whether the declaration has a primary template, and so is a specialization.

        It tells `box` from `box<>`, since neither has arguments.
    */
    bool primary = false;

    /** Whether the template has a requires-clause or a type-constraint.

        It is true for `template <std::integral T> struct box<T>`.
    */
    bool constrained = false;

    /** Whether the declaration is a specialization that is only used.
    */
    bool implicit = false;

    /** The owner of `args` and `params`, or null for a symbol, which has them itself.

        A signature parsed from a tagfile owns them. Its copies share the owner.
    */
    std::shared_ptr<void const> storage;
};

/*  Return the template signature of a symbol.

    Its `present` is false when the symbol is neither a template nor a
    specialization.
*/
MRDOCS_DECL
TemplateSignature
templateSignature(Symbol const& symbol);

} // detail

} // mrdocs

#endif // MRDOCS_API_DETAIL_CORPUS_TEMPLATESIGNATURE_HPP
