//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSLOOKUPOPERATIONS_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSLOOKUPOPERATIONS_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/TypeTraits/Concepts.hpp>
#include <mrdocs/detail/Corpus/FunctionSignature.hpp>
#include <mrdocs/detail/Corpus/VisibleMembersView.hpp>
#include <mrdocs/detail/Corpus/NameIndex.hpp>
#include <mrdocs/detail/Corpus/TemplateSignature.hpp>
#include <mrdocs/detail/Corpus/NodeAndText.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::detail {

/*  The symbols of a corpus, as a source of the lookup.

    @code{.cpp}
    namespace lib {
    struct widget { void show(); };
    inline namespace v1 { enum color { red }; }
    }
    @endcode
    The comments of the members use this example too:
    @code{.cpp}
    CorpusLookupOperations const source(corpus, index);
    Symbol const* const global = source.global();
    ParsedRefComponent component;
    component.Name = "lib";
    CorpusLookupOperations::VisibleMembersView const found =
        source.visibleMembers(global, component);
    Symbol const* const lib = *found.begin();
    std::string_view const name = source.name(lib);
    assert(name == "lib");
    @endcode
    A node is a pointer to a symbol, or null. The members of a scope come from
    the `NameIndex`, which finds them by name without a loop over all of them.
*/
class CorpusLookupOperations
{
    // The corpus, which must outlive the source
    Corpus const* corpus_;

    // The members of each scope by name, which must outlive the source
    NameIndex const* index_;

public:
    // A symbol, or null
    using Node = Symbol const*;

    // The component that a view finds the members of, which must outlive the view
    using SearchedName = ParsedRefComponent const*;

    /*  The members that `visibleMembers` returns, which it finds one at a time. */
    using VisibleMembersView =
        detail::VisibleMembersView<CorpusLookupOperations>;

    /*  Construct the source of a corpus. Both arguments must outlive it. */
    CorpusLookupOperations(Corpus const& corpus, NameIndex const& index) noexcept;

    /*  Return the class or the scope that a member is declared in, or null when the corpus does not have it.

        @code{.cpp}
        struct base { void draw(); };
        struct derived : base {};
        @endcode
        With `inherit-base-members: copy-all`, `derived` has a copy of `draw`. The
        parent of the copy is `derived`, and it is declared in `base`.
    */
    Symbol const*
    declaredIn(Symbol const* node) const;

    // The members the `LookupSource` concept requires

    /*  Return the symbol of the global namespace.
    */
    Node
    global() const;

    /*  Return the members of a scope with the name of a component.

        The members of an inline namespace and of an unscoped enum are also
        members of the scope around it, so `red` is a member of `lib`. The ones
        declared in the scope itself come first.

        @param component The component, which must outlive the view.
    */
    VisibleMembersView
    visibleMembers(
        Node scope,
        ParsedRefComponent const& component) const;

    /*  Refuse a temporary component, which the view would outlive. */
    VisibleMembersView
    visibleMembers(
        Node scope,
        ParsedRefComponent const&& component) const = delete;

    /*  Return the scope a symbol is declared in, or null for the global namespace.
    */
    Node
    parent(Node node) const;

    /*  Return the kind of a symbol, or `SymbolKind::Namespace` for null.
    */
    SymbolKind
    kind(Node node) const noexcept;

    /*  Return the name of a symbol, without its scopes and template arguments. */
    std::string_view
    name(Node node) const noexcept;

    /*  Return the base classes of a class, each one with the symbol that Clang found for it.

        `lookupFirst` is true for a base class without a symbol. It is also true
        for one with template arguments, such as `lib::box<int>`, when its symbol
        has no page or is an alias. A base class such as `decltype(origin)` has
        an empty node and an empty text.

        @return A view of the base classes, valid while the class does not change.
    */
    range_of<NodeAndText<Node>> auto
    bases(Node const record) const
    {
        std::span<BaseInfo const> const written =
            record && record->isRecord()
                ? std::span<BaseInfo const>(record->asRecord().Bases)
                : std::span<BaseInfo const>();
        return written | std::views::transform(
            [source = *this](BaseInfo const& base)
            {
                return source.baseTarget(base);
            });
    }

    /*  Return the target of an alias, with the symbol that Clang found for it.

        @code{.cpp}
        using item = lib::widget;
        @endcode
        @code{.cpp}
        NodeAndText<Symbol const*> const target = source.aliasTarget(item);
        assert(target.node == widget);
        assert(target.text == "lib::widget");
        assert(!target.lookupFirst);
        @endcode
        `lookupFirst` is true when the symbol has no page, since a lookup of the
        text can find one that has.

        An alias is a typedef, a namespace alias or a using-declaration. The node
        is empty for a using-declaration of a function or an enumerator.
    */
    NodeAndText<Node>
    aliasTarget(Node alias) const;

    /*  Return the type of a typedef, or nothing for another symbol. */
    Optional<Polymorphic<Type>>
    aliasedType(Node node) const;

    /*  Return the function signature of a symbol. */
    FunctionSignature
    function(Node node) const;

    /*  Return the template signature of a symbol. */
    TemplateSignature
    templ(Node node) const;

    /*  Return an empty text. Only a tagfile has the template arguments as text. */
    std::string_view
    argumentsText(Node node) const noexcept;

    // The steps the `VisibleMembersSource` concept requires

    /*  Return the members declared in a scope itself that have the name of a component. */
    std::span<ScopeMembers::Entry const>
    directMembers(Node scope, SearchedName component) const;

    /*  Return the symbol of an entry that `directMembers` returned.

        Every one of them has the name, so the component is not used.
    */
    static
    Node
    matching(ScopeMembers::Entry const& entry, SearchedName component) noexcept;

    /*  Return the inline namespace or unscoped enum that comes after another one in a scope.

        With `inline-namespace-members: copy`, the enum `color` is a member of `v1`
        and of `lib`:
        @code{.cpp}
        Symbol const* const first = source.nextTransparent(lib, nullptr);
        Symbol const* const inside = source.nextTransparent(v1, nullptr);
        Symbol const* const second = source.nextTransparent(lib, v1);
        assert(first == v1);
        assert(inside == color);
        assert(second == color);
        @endcode

        @param scope The scope.
        @param previous The one before it, or null for the first one.
        @return The next one, or null after the last one. One that the scope has
        twice is returned once.

        # Complexity
        O(log t) expected for the t inline namespaces and unscoped enums of the
        scope, plus O(log e) for each one it looks at, for the e scopes that
        have it.
    */
    Node
    nextTransparent(Node scope, Node previous) const;

private:
    /*  Return the symbol with an ID, or null when the corpus does not have it. */
    Symbol const*
    find(SymbolID const& id) const;

    /*  Return the name of a base class, as `bases` does. */
    NodeAndText<Node>
    baseTarget(BaseInfo const& base) const;
};

} // mrdocs::detail

#endif
