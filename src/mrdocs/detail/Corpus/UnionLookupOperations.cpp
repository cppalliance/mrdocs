//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "UnionLookupOperations.hpp"
#include "Lookup.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace mrdocs::detail {

namespace {

/*  Return the name a tagfile lists a symbol by, with the template arguments of every part.

    # Example
    @code{.cpp}
    namespace lib {
    template<class T> struct box;
    template<> struct box<int> { void get() const; };
    }
    namespace std { inline namespace __1 { template<class T> class vector; } }
    @endcode
    @code{.cpp}
    std::string const ofGet = referenceName(source, *get, false);
    std::string const full = referenceName(source, *vector, false);
    std::string const bare = referenceName(source, *vector, true);
    std::string const expected = "lib::box<int>::get() const";
    assert(ofGet == expected);
    assert(full == "std::__1::vector");
    assert(bare == "std::vector");
    @endcode

    A member a record inherits is named in the base that declares it, where
    a tagfile lists it. A symbol with a part that has no name, or with a
    scope the corpus does not hold, has no such name.

    @param source The corpus.
    @param symbol The symbol.
    @param skipInline Whether the inline namespaces around the symbol are
    left out of the name.
    @return The name, or the empty string.
*/
std::string
referenceName(
    CorpusLookupOperations const& source,
    Symbol const& symbol,
    bool const skipInline)
{
    Symbol const* const root = source.global();
    std::vector<Symbol const*> parts;
    for (Symbol const* n = &symbol; n != root; n = source.declaredIn(n))
    {
        if (!n)
        {
            return {};
        }
        // An inline namespace around the symbol adds no part of its own
        if (skipInline && n != &symbol && n->isNamespace() &&
            n->asNamespace().IsInline)
        {
            continue;
        }
        if (n->Name.empty())
        {
            return {};
        }
        parts.push_back(n);
    }
    std::string result;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it)
    {
        result += result.empty() ? "" : "::";
        result += (*it)->Name;
        TemplateSignature const templ = source.templ(*it);
        bool first = true;
        for (Polymorphic<TArg> const& arg: templ.args)
        {
            result += first ? "<" : ", ";
            result += toString(*arg);
            first = false;
        }
        result += first ? "" : ">";
    }
    FunctionSignature const F = source.function(&symbol);
    if (!result.empty() && F.isFunction)
    {
        result += "(";
        for (std::size_t i = 0; i < F.paramCount(); ++i)
        {
            result += i ? ", " : "";
            result += toString(*F.paramType(i));
        }
        if (F.variadic)
        {
            result += F.paramCount() ? ", ..." : "...";
        }
        result += ")";
        result += F.isConst ? " const" : "";
        result += F.isVolatile ? " volatile" : "";
        if (F.refQualifier == ReferenceKind::LValue)
        {
            result += " &";
        }
        else if (F.refQualifier == ReferenceKind::RValue)
        {
            result += " &&";
        }
    }
    return result;
}

} // (anon)

Optional<tagfile::EntryIndex>
UnionLookupOperations::
entryOf(Symbol const& symbol) const
{
    MRDOCS_CHECK_OR(files_->size() != 0, std::nullopt);
    MRDOCS_CHECK_OR(symbol.id != SymbolID::global, files_->global());
    std::string const full = referenceName(corpus_, symbol, false);
    MRDOCS_CHECK_OR(!full.empty(), std::nullopt);
    Optional<tagfile::EntryIndex> entry = findByQualifiedName(*files_, full);
    if (!entry)
    {
        std::string const bare = referenceName(corpus_, symbol, true);
        MRDOCS_CHECK_OR(!bare.empty() && bare != full, std::nullopt);
        entry = findByQualifiedName(*files_, bare);
    }
    bool const primaryTemplate = symbol.isRecord() &&
        symbol.asRecord().Template &&
        symbol.asRecord().Template->Args.empty();
    MRDOCS_CHECK_OR(!primaryTemplate || !files_->templ(entry).primary,
        std::nullopt);
    return entry;
}

Optional<tagfile::EntryIndex>
UnionLookupOperations::
entryIn(Node const& node) const
{
    MRDOCS_CHECK_OR(!node.entry() && node.symbol(), node.entry());
    Optional<tagfile::EntryIndex> const entry = entryOf(*node.symbol());
    MRDOCS_CHECK_OR(entry && node.symbol()->isRecord(), entry);
    // The page of the template can document a specialization the project
    // declares, which has members of its own
    TemplateSignature const templ = corpus_.templ(node.symbol());
    MRDOCS_CHECK_OR(!templ.primary || templ.implicit ||
        entryDocumentsSymbol(templ, files_->templ(entry)), std::nullopt);
    return entry;
}

UnionLookupOperations::Node
UnionLookupOperations::
global() const
{
    return NameNode(corpus_.global());
}

UnionLookupOperations::Node
UnionLookupOperations::
parent(Node const& node) const
{
    return node.symbol()
        ? NameNode(corpus_.parent(node.symbol()))
        : NameNode(files_->parent(node.entry()));
}

std::vector<UnionLookupOperations::Node>
UnionLookupOperations::
visibleMembers(Node const& scope, ParsedRefComponent const& component) const
{
    std::vector<Node> result;
    for (Symbol const* const member:
         corpus_.visibleMembers(scope.symbol(), component))
    {
        result.emplace_back(member);
    }
    for (Optional<tagfile::EntryIndex> const member:
         files_->visibleMembers(entryIn(scope), component))
    {
        result.emplace_back(member);
    }
    return result;
}

NodeAndText<UnionLookupOperations::Node>
UnionLookupOperations::
aliasTarget(Node const& alias) const
{
    return alias.symbol()
        ? asUnion(corpus_.aliasTarget(alias.symbol()))
        : asUnion(files_->aliasTarget(alias.entry()));
}

SymbolKind
UnionLookupOperations::
kind(Node const& node) const noexcept
{
    return node.symbol()
        ? corpus_.kind(node.symbol())
        : files_->kind(node.entry());
}

std::string_view
UnionLookupOperations::
name(Node const& node) const noexcept
{
    return node.symbol()
        ? corpus_.name(node.symbol())
        : files_->name(node.entry());
}

Optional<Polymorphic<Type>>
UnionLookupOperations::
aliasedType(Node const& node) const
{
    return node.symbol()
        ? corpus_.aliasedType(node.symbol())
        : files_->aliasedType(node.entry());
}

FunctionSignature
UnionLookupOperations::
function(Node const& node) const
{
    return node.symbol()
        ? corpus_.function(node.symbol())
        : files_->function(node.entry());
}

TemplateSignature
UnionLookupOperations::
templ(Node const& node) const
{
    return node.symbol()
        ? corpus_.templ(node.symbol())
        : files_->templ(node.entry());
}

std::string_view
UnionLookupOperations::
argumentsText(Node const& node) const
{
    return node.symbol()
        ? std::string_view()
        : files_->argumentsText(node.entry());
}

} // mrdocs::detail
