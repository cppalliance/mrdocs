//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_SPECIALIZATIONSET_HPP
#define MRDOCS_API_DETAIL_CORPUS_SPECIALIZATIONSET_HPP

#include <mrdocs/Metadata.hpp>
#include <cstddef>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace mrdocs::detail {

/*  One specialization of a class template, with its arguments in the form that a lookup compares.

    @code{.cpp}
    using count = int;
    template <class T, class U = T> struct box;
    template <class T> struct box<T*, count>;
    template <> struct box<char>;
    @endcode
    For the second template, `params` is `T` and `pattern` is `T*, int`. For the
    third one, `params` is empty and `pattern` is `char, char`.

    @tparam Node The node type of the source.
*/
template <class Node>
struct SpecializationEntry
{
    // The specialization
    Node node{};

    // The template parameters of the specialization, which stand for any
    // argument. The symbol or the tagfile entry owns them
    std::span<Polymorphic<TParam> const> params;

    // The arguments of the specialization, with the default arguments of the
    // primary template added and each alias replaced by its target
    std::vector<Polymorphic<TArg>> pattern;

    // Whether the arguments cannot tell if the specialization applies, because
    // of a constraint. It is true for
    // `template <class T, class U> requires (sizeof(T) > 4) struct box<T, U>`.
    // It is also true for a `box<T, U>` without a known constraint, since a
    // constraint is the only difference that it can have from the primary
    // template
    bool constrained = false;

    // One flag per argument of `pattern`, true when C++ cannot deduce a
    // parameter from it. For `box<T, typename T::item>`, the flags are false
    // and true. It is empty for an explicit specialization
    std::vector<bool> loose;

    // Whether `loose` has a true flag
    bool anyLoose = false;
};

/*  The specializations of one class template in one scope.

    @code{.cpp}
    template <class T, class U = T> struct box;
    template <class T> struct box<T*>;
    template <class T, class U> requires (sizeof(T) > 4) struct box<T, U>;
    template <> struct box<char>;
    @endcode
    The set has the first template in `primary`, the second one in `partials`,
    the third one in `constrained`, and the last one in
    `explicitSpecializations`.

    @tparam Node The node type of the source.
*/
template <class Node>
struct SpecializationSet
{
    // One of the specializations
    using Entry = SpecializationEntry<Node>;

    // The primary template, or an empty node when a tagfile lists only
    // specializations
    Node primary{};

    // The template parameters of the primary template: `T` and `U = T`
    std::span<Polymorphic<TParam> const> primaryParams;

    // Whether `primaryParams` have all the default arguments of the source. It
    // is true for a symbol of the corpus. A tagfile can leave them out
    bool primaryListsDefaults = false;

    // The explicit specializations. The key is the `argumentsKey` of the
    // arguments, which is `char,char,` for `box<char>`. Two of them can have the
    // same key, such as `box<lib::node>` and `box<other::node>`
    std::unordered_map<std::string, std::vector<Entry>>
        explicitSpecializations;

    // The partial specializations without a constraint
    std::vector<Entry> partials;

    // The specializations with `constrained` set
    std::vector<Entry> constrained;
};

} // mrdocs::detail

#endif // MRDOCS_API_DETAIL_CORPUS_SPECIALIZATIONSET_HPP
