//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_LOOKUPSOURCE_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_LOOKUPSOURCE_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/Metadata/Symbol/SymbolKind.hpp>
#include <mrdocs/Support/TypeTraits/Concepts.hpp>
#include <mrdocs/detail/Corpus/FunctionSignature.hpp>
#include <mrdocs/detail/Corpus/TemplateSignature.hpp>
#include <mrdocs/detail/Corpus/NodeAndText.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <concepts>
#include <ranges>
#include <string_view>

namespace mrdocs::detail {

/*  Satisfied for a class that a lookup can read declarations from.

    @code{.cpp}
    static_assert(LookupSource<CorpusLookupOperations>);
    static_assert(LookupSource<tagfile::TagfileIndex>);
    static_assert(LookupSource<UnionLookupOperations>);
    @endcode
    A node of the source is one declaration, or nothing:

    | Source                   | Declarations  | Node                             |
    |--------------------------|---------------|----------------------------------|
    | `CorpusLookupOperations` | of a corpus   | `Symbol const*`                  |
    | `tagfile::TagfileIndex`  | of tagfiles   | `Optional<tagfile::EntryIndex>`  |
    | `UnionLookupOperations`  | of both       | `NameNode`                       |

    A default node is empty. It is the scope around the global namespace, for
    example. Every operation accepts it, and gives an empty result for it.

    @tparam S The type to check.
*/
template <class S>
concept LookupSource = requires(
    S const& source,
    typename S::Node const node,
    ParsedRefComponent const& component)
{
    // The default node is empty, and a node is the key of a map
    requires std::default_initializable<typename S::Node>;
    requires std::totally_ordered<typename S::Node>;
    { static_cast<bool>(node) };
    // The global namespace: the node of `::`
    { source.global() } -> std::same_as<typename S::Node>;
    // The scope around a node: `lib` for `lib::widget`
    { source.parent(node) } -> std::same_as<typename S::Node>;
    // The members of a scope and of its inline namespaces that have the name
    // of a component
    { source.visibleMembers(node, component) } ->
        range_of<typename S::Node>;
    // The base classes of a class: `shape` for `struct circle : shape {}`
    { source.bases(node) } -> range_of<NodeAndText<typename S::Node>>;
    // The target of an alias: `lib` for `namespace shapes = lib`
    { source.aliasTarget(node) } ->
        std::same_as<NodeAndText<typename S::Node>>;
    // The kind of the declaration, such as a namespace or a class
    { source.kind(node) } -> std::same_as<SymbolKind>;
    // The name without its scopes: `widget` for `lib::widget`
    { source.name(node) } -> std::convertible_to<std::string_view>;
    // The type of an alias: `box<int>` for `using item = box<int>`
    { source.aliasedType(node) } ->
        std::same_as<Optional<Polymorphic<Type>>>;
    // The parameters and qualifiers of a function: `(int) const`
    { source.function(node) } -> std::same_as<FunctionSignature>;
    // The template parameters and arguments: `class T` and `T*` for
    // `template <class T> struct box<T*>`
    { source.templ(node) } -> std::same_as<TemplateSignature>;
    // The template arguments in the text of a tagfile: ` int ` for
    // `box< int >`. It is empty for a symbol
    { source.argumentsText(node) } -> std::same_as<std::string_view>;
};

} // mrdocs::detail

#endif
