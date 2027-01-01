//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_TEMPLATEARGUMENTS_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_TEMPLATEARGUMENTS_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/detail/Corpus/SpecializationSet.hpp>
#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mrdocs::detail {

/*  The number of aliases that a lookup follows, one after the other, in a type.

    Two aliases of a tagfile can name each other, and the limit ends the lookup.
    `canonicalType` follows twice as many.
*/
inline constexpr std::size_t maxAliasDepth = 8;

/*  Join names into a qualified name, last one first: `vector` and `std` give `std::vector`. */
std::string
joinOutermostFirst(std::vector<std::string_view> const& innermostFirst);

/*  Return the `Name` of a qualified name in a text, such as `lib::box`.

    @param qualified The text.
    @param args The template arguments of the last component, which are moved
    from, or null.
*/
Polymorphic<Name>
makeQualifiedName(
    std::string_view qualified,
    std::vector<Polymorphic<TArg>>* args);

/*  Return template arguments with the default ones of the primary template added.

    @code{.cpp}
    template <class T, class U = T> struct pair;
    @endcode
    The argument `int` gives `int, int`. Nothing is added after a parameter
    without a default argument, or for a pack.
*/
std::vector<Polymorphic<TArg>>
withDefaults(
    std::span<Polymorphic<TParam> const> primary,
    std::vector<Polymorphic<TArg>> args);

/*  Return the type of an alias template, with arguments in the place of its parameters.

    With `template <class T> using wrap = box<T*>;`, the argument `int` gives
    `box<int*>`. The result is nothing when the type is not a name, as in
    `template <class T> using pointer = T*;`.
*/
Optional<Polymorphic<Type>>
expandAliasTemplate(
    std::span<Polymorphic<TParam> const> params,
    Polymorphic<Type> const& type,
    std::vector<Polymorphic<TArg>> const& written);

/*  Return the tokens of a C++ type or expression.

    `::a<int>::template b<c>` gives `a`, `<`, `int`, `>`, `::`, `b`, `<`,
    `c` and `>`. The keyword `template` and the global `::` are left out.
*/
std::vector<std::string_view>
tokensOf(std::string_view text);

/*  Return the identifiers in the text of an expression, each one once.

    The text `sizeof(T) * N + N` gives `T` and `N`, and `sizeof(double) * N`
    gives `N`. Keywords, `size_t` and numbers are left out. The results point
    into `expression`.
*/
std::vector<std::string_view>
identifiersInExpression(std::string_view expression);

/*  Return a text for template arguments, which is the same for each way to write them.

    `lib::box<int>, other::socket*` and `box< int >,socket *` both give
    `box<int>,socket*,`. The text has no scopes, so it is also the same for
    `lib::socket*`. Two lists with the same text still have to be compared.
*/
std::string
argumentsKey(std::vector<Polymorphic<TArg>> const& args);

/*  The functions that a comparison of specializations calls to look up a name.

    @code{.cpp}
    template <class T> struct box;
    template <class T> using wrap = box<T>;
    using count = int;
    @endcode
    `followAliases` changes the argument `box<count>` to `box<int>`. `isRecord`
    returns true for `box` and false for `wrap`.

    @tparam Node The node type of the source.
*/
template <class Node>
struct SpecializationHooks
{
    /*  Return template arguments with each alias in them replaced by its target.

        The second argument is the template parameters of a partial
        specialization, when the arguments are the ones of it. A name of a
        parameter does not change.
    */
    std::function<std::vector<Polymorphic<TArg>>(
        std::vector<Polymorphic<TArg>>,
        std::span<Polymorphic<TParam> const>)> followAliases;

    /*  Return whether a qualified name is the name of a class. */
    std::function<bool(std::string const&)> isRecord;
};

} // mrdocs::detail

#endif
