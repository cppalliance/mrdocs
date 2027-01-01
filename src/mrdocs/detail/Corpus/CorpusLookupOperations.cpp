//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "CorpusLookupOperations.hpp"
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mrdocs::detail {

CorpusLookupOperations::
CorpusLookupOperations(Corpus const& corpus, NameIndex const& index) noexcept
    : corpus_(&corpus)
    , index_(&index)
{
}

CorpusLookupOperations::Node
CorpusLookupOperations::
global() const
{
    return &corpus_->globalNamespace();
}

Symbol const*
CorpusLookupOperations::
find(SymbolID const& id) const
{
    Optional<Symbol const&> const symbol = corpus_->get(id);
    return symbol ? &*symbol : nullptr;
}

CorpusLookupOperations::VisibleMembersView
CorpusLookupOperations::
visibleMembers(
    Node const scope,
    ParsedRefComponent const& component) const
{
    return {*this, &component, scope};
}

std::span<ScopeMembers::Entry const>
CorpusLookupOperations::
directMembers(Node const scope, SearchedName const component) const
{
    Optional<ScopeMembers const&> const table = index_->scopeMembers(scope->id);
    return table
        ? table->candidates(*component)
        : std::span<ScopeMembers::Entry const>();
}

CorpusLookupOperations::Node
CorpusLookupOperations::
matching(ScopeMembers::Entry const& entry, SearchedName) noexcept
{
    return entry.symbol;
}

CorpusLookupOperations::Node
CorpusLookupOperations::
nextTransparent(Node const scope, Node const previous) const
{
    // The members of an enum are its enumerators
    if (scope->isEnum())
    {
        return nullptr;
    }
    Optional<ScopeMembers const&> const table = index_->scopeMembers(scope->id);
    if (!table)
    {
        return nullptr;
    }
    auto it = table->transparent.begin();
    if (previous)
    {
        Optional<std::uint64_t> const place =
            index_->placeIn(scope->id, previous->id);
        MRDOCS_ASSERT(place);
        it = std::ranges::upper_bound(
            table->transparent, *place, {}, &ScopeMembers::Entry::order);
    }
    for (; it != table->transparent.end(); ++it)
    {
        Symbol const* const member = it->symbol;
        // A member a scope lists twice counts at its first place
        if (index_->placeIn(scope->id, member->id) == it->order)
        {
            return member;
        }
    }
    return nullptr;
}

NodeAndText<CorpusLookupOperations::Node>
CorpusLookupOperations::
baseTarget(BaseInfo const& base) const
{
    NodeAndText<Node> target;
    if (base.Type.valueless_after_move() || !base.Type->isNamed())
    {
        return target;
    }
    target.node = find(base.Type->namedSymbol());
    target.text = toString(*base.Type);
    // A recorded symbol extracted as a dependency or as
    // implementation-defined names the template, or an instantiation of it,
    // rather than the specialization the arguments select
    target.lookupFirst = !target.node ||
        ((!mightGenerate(*target.node) ||
          target.node->isTypedef()) &&
         target.text.find('<') != std::string::npos);
    return target;
}

CorpusLookupOperations::Node
CorpusLookupOperations::
parent(Node const node) const
{
    return node ? find(node->Parent) : nullptr;
}

Symbol const*
CorpusLookupOperations::
declaredIn(Symbol const* const node) const
{
    MRDOCS_CHECK_OR(node, nullptr);
    return find(
        node->InheritedFrom ? *node->InheritedFrom : node->Parent);
}

SymbolKind
CorpusLookupOperations::
kind(Node const node) const noexcept
{
    return node ? node->Kind : SymbolKind::Namespace;
}

std::string_view
CorpusLookupOperations::
name(Node const node) const noexcept
{
    return node ? std::string_view(node->Name) : std::string_view();
}

NodeAndText<CorpusLookupOperations::Node>
CorpusLookupOperations::
aliasTarget(Node const alias) const
{
    NodeAndText<Node> target;
    if (!alias)
    {
        return target;
    }
    if (auto const* const typedefSymbol = alias->asTypedefPtr())
    {
        if (!typedefSymbol->Type.valueless_after_move())
        {
            Type const& type = *typedefSymbol->Type;
            target.node = find(type.namedSymbol());
            target.text = type.isNamed() ? toString(type) : std::string();
        }
    }
    else if (auto const* const namespaceAlias = alias->asNamespaceAliasPtr())
    {
        target.node = find(namespaceAlias->AliasedSymbol.id);
        target.text = toString(namespaceAlias->AliasedSymbol);
    }
    else if (auto const* const usingSymbol = alias->asUsingPtr())
    {
        // A using-declaration of a function or an enumerator names no
        // symbol with members of its own to step into
        if (!usingSymbol->ShadowDeclarations.empty())
        {
            Symbol const* const shadow =
                find(usingSymbol->ShadowDeclarations.front());
            if (shadow && (shadow->isRecord() || shadow->isEnum() ||
                           shadow->isTypedef()))
            {
                target.node = shadow;
            }
        }
        if (usingSymbol->Class != UsingClass::Enum &&
            !usingSymbol->IntroducedName.valueless_after_move())
        {
            target.text = toString(*usingSymbol->IntroducedName);
        }
    }
    target.lookupFirst = !target.node ||
        !mightGenerate(*target.node);
    return target;
}

Optional<Polymorphic<Type>>
CorpusLookupOperations::
aliasedType(Node const node) const
{
    if (!node)
    {
        return std::nullopt;
    }
    auto const* const typedefSymbol = node->asTypedefPtr();
    if (typedefSymbol && !typedefSymbol->Type.valueless_after_move())
    {
        return typedefSymbol->Type;
    }
    return std::nullopt;
}

FunctionSignature
CorpusLookupOperations::
function(Node const node) const
{
    return node ? functionSignature(*node) : FunctionSignature{};
}

TemplateSignature
CorpusLookupOperations::
templ(Node const node) const
{
    return node ? templateSignature(*node) : TemplateSignature{};
}

std::string_view
CorpusLookupOperations::
argumentsText(Node) const noexcept
{
    return {};
}

} // mrdocs::detail
