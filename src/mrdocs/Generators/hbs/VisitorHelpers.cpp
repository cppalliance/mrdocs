//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "VisitorHelpers.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Name.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include <mrdocs/Support/Container/Algorithm.hpp>

namespace mrdocs::hbs {

namespace {

// Resolve a typedef to its underlying Info type
Symbol const*
resolveTypedef(Corpus const& c, Symbol const& I)
{
    if (I.isTypedef())
    {
        auto const& TI = I.asTypedef();
        MRDOCS_CHECK_OR(TI.Type, &I);
        MRDOCS_ASSERT(!TI.Type.valueless_after_move());
        Type const& T = *TI.Type;
        MRDOCS_CHECK_OR(T.Kind == TypeKind::Named, &I);
        auto const& NT = T.asNamed();
        MRDOCS_CHECK_OR(NT.Name, &I);
        Optional<Symbol const&> resolved = c.get(NT.Name->id);
        MRDOCS_CHECK_OR(resolved, &I);
        if (resolved->Kind == SymbolKind::Typedef)
        {
            return resolveTypedef(c, *resolved);
        }
        return &*resolved;
    }
    return &I;
}

/* Look for an equivalent symbol in the parent Info
 */
Symbol const*
findPrimarySiblingWithUrl(Corpus const& c, Config const& config, Symbol const& I, Symbol const& parent)
{
    // Look for the primary sibling in the parent scope
    MRDOCS_CHECK_OR(parent, nullptr);
    return visit(parent, [&]<typename InfoTy>(InfoTy const& U)
        -> Symbol const*
    {
        if constexpr (SymbolParent<InfoTy>)
        {
            namespace stdv = std::ranges::views;
            auto sameNameSiblings =
                allMembers(U) |
                stdv::transform([&](SymbolID const& siblingID)
                {
                    return c.get(siblingID);
                }) |
                stdv::filter([&](Optional<Symbol const&> const& sibling)
                {
                    return sibling && sibling->Name == I.Name;
                });
            for (Optional<Symbol const&> const sibling: sameNameSiblings)
            {
                if (!sibling ||
                    !shouldGenerate(*sibling, config))
                {
                    continue;
                }
                bool const isPrimarySibling = visit(*sibling, [&](auto const& V)
                {
                    if constexpr (requires { V.Template; })
                    {
                        Optional<TemplateInfo> const& Template = V.Template;
                        MRDOCS_CHECK_OR(Template, false);
                        return !Template->Params.empty() && Template->Args.empty();
                    }
                    return false;
                });
                if (isPrimarySibling)
                {
                    return &*sibling;
                }
            }
        }
        return nullptr;
    });
}

Symbol const*
findPrimarySiblingWithUrl(Corpus const& c, Config const& config, Symbol const& I);

/* Find the parent and look for equivalent symbol in the parent

   This function will look for the parent and, if the parent
   should be generated but its member should not, we look
   for an equivalent symbol in the parent.

   On the other hand, if the parent should not be generated,
   we look for a symbol equivalent to the parent, and then look
   for an equivalent symbol in the parent.
 */
Symbol const*
findDirectPrimarySiblingWithUrl(Corpus const& c, Config const& config, Symbol const& I)
{
    // If the parent is a scope, look for a primary sibling
    // in the parent scope for which we want to generate the URL
    Optional<Symbol const&> const parentSymbol = c.get(I.Parent);
    MRDOCS_CHECK_OR(parentSymbol, nullptr);
    Symbol const* parent = &*parentSymbol;
    if (!shouldGenerate(*parent, config))
    {
        parent = findPrimarySiblingWithUrl(c, config, *parent);
        MRDOCS_CHECK_OR(parent, nullptr);
    }
    return findPrimarySiblingWithUrl(c, config, I, *parent);
}

/* Resolve typedefs and look for equivalent symbol

    This function will resolve typedefs and look for an equivalent
    symbol in the parent scope for which we want to generate the URL.
 */
Symbol const*
findResolvedPrimarySiblingWithUrl(Corpus const& c, Config const& config, Symbol const& I)
{
    // Check if this info is a specialization or a typedef to
    // a specialization, otherwise there's nothing to resolve
    bool const isSpecialization = visit(I, [&]<typename InfoTy>(InfoTy const& U)
    {
        // The symbol is a specialization
        if constexpr (requires { U.Template; })
        {
            Optional<TemplateInfo> const& Template = U.Template;
            if (Template &&
                !Template->Args.empty())
            {
                return true;
            }
        }
        // The symbol is a typedef to a specialization
        if constexpr (std::same_as<InfoTy, TypedefSymbol>)
        {
            auto const& TOpt = U.Type;
            MRDOCS_ASSERT(!TOpt.valueless_after_move());
            Type const& T = *TOpt;
            MRDOCS_CHECK_OR(T.Kind == TypeKind::Named, false);
            auto const& NT = T.asNamed();
            MRDOCS_CHECK_OR(NT.Name, false);
            MRDOCS_CHECK_OR(NT.Name->isSpecialization(), false);
            return true;
        }
        return false;
    });
    MRDOCS_CHECK_OR(isSpecialization, nullptr);

    // Find the parent scope containing the primary sibling
    // for which we want to generate the URL
    Optional<Symbol const&> const parentSymbol = c.get(I.Parent);
    MRDOCS_CHECK_OR(parentSymbol, nullptr);
    Symbol const* parent = &*parentSymbol;

    // If the parent is a typedef, resolve it
    // so we can iterate the members of this scope.
    // We can't find siblings in a typedef because
    // it's not a scope.
    if (parent->Kind == SymbolKind::Typedef)
    {
        parent = resolveTypedef(c, *parent);
        MRDOCS_CHECK_OR(parent, nullptr);
    }

    // If the resolved parent is also a specialization or
    // a dependency for which there's no URL, we attempt to
    // find the primary sibling for the parent so we take
    // the URL from it.
    if (!shouldGenerate(*parent, config))
    {
        parent = findPrimarySiblingWithUrl(c, config, *parent);
        MRDOCS_CHECK_OR(parent, nullptr);
    }

    return findPrimarySiblingWithUrl(c, config, I, *parent);
}

Symbol const*
findPrimarySiblingWithUrl(Corpus const& c, Config const& config, Symbol const& I)
{
    if (Symbol const* primary = findDirectPrimarySiblingWithUrl(c, config, I))
    {
        return primary;
    }
    return findResolvedPrimarySiblingWithUrl(c, config, I);
}

/* Find the member of a scope that documents a symbol, per `isPageOfMember`.

    Only a member for which we generate a page counts, and the result is
    nullptr when the scope holds none.

    A symbol is matched by its name and its kind, not by its type, because a
    scope can hold a class and a function of one name. A function is also
    matched by the overload set of its name.
 */
Symbol const*
findMemberWithUrl(
    Corpus const& c, Config const& config, Symbol const& I, Symbol const& scope)
{
    return visit(scope, [&]<typename InfoTy>(InfoTy const& U)
        -> Symbol const*
    {
        if constexpr (SymbolParent<InfoTy>)
        {
            for (SymbolID const& id: allMembers(U))
            {
                Optional<Symbol const&> member = c.get(id);
                if (member && isPageOfMember(*member, I) &&
                    shouldGenerate(*member, config))
                {
                    return &*member;
                }
            }
        }
        return nullptr;
    });
}

/*  Return true for a class with template arguments that is in no other one.

    `Corpus::getTemplate` picks the template of such a class only: it looks up
    `box<int>`, and neither `box` nor the `inner` of `box<int>::inner<char>`.
*/
bool
isOutermostSpecialization(Corpus const& c, Symbol const& I)
{
    auto const hasArguments = [](Symbol const& symbol)
    {
        return symbol.isRecord() && symbol.asRecord().Template &&
            !symbol.asRecord().Template->Args.empty();
    };
    Optional<Symbol const&> scope = c.get(I.Parent);
    MRDOCS_CHECK_OR(hasArguments(I) && scope, false);
    while (scope && !hasArguments(*scope))
    {
        scope = c.get(scope->Parent);
    }
    return !scope;
}

} // (anon)

bool
isPageOfMember(Symbol const& page, Symbol const& I)
{
    return page.Name == I.Name &&
        (page.Kind == I.Kind || (page.isOverloads() && I.isFunction()));
}

/* Return the symbol with the page that documents a specialization.

    For `box<int*>`, a dependency with no page of its own, it is the
    primary template `box`. The result is null when there is no such page,
    as when the config excludes `lib::**`.
*/
Symbol const*
findPrimaryURLInfo(Corpus const& c, Config const& config, Symbol const& I)
{
    return findPrimarySiblingWithUrl(c, config, I);
}

Symbol const*
findEnclosingURLInfo(
    Corpus const& c,
    Config const& config,
    Symbol const& I,
    std::function<Optional<Symbol const&>(Symbol const&)> const&
        instantiationSource)
{
    Optional<Symbol const&> const parentSymbol = c.get(I.Parent);
    MRDOCS_CHECK_OR(parentSymbol, nullptr);
    Symbol const* parent = &*parentSymbol;
    MRDOCS_CHECK_OR(!parent->isNamespace(), nullptr);
    if (shouldGenerate(*parent, config))
    {
        return parent;
    }
    // The symbol is a member of an implicit instantiation: the same member
    // of the specialization the instantiation comes from has a page of its
    // own
    bool const hasSource =
        instantiationSource && isOutermostSpecialization(c, *parent);
    Optional<Symbol const&> source;
    if (hasSource)
    {
        source = instantiationSource(*parent);
    }
    if (source && shouldGenerate(*source, config))
    {
        Symbol const* const member = findMemberWithUrl(c, config, I, *source);
        return member ? member : &*source;
    }
    parent = findPrimarySiblingWithUrl(c, config, *parent);
    MRDOCS_CHECK_OR(parent, nullptr);
    MRDOCS_CHECK_OR(!parent->isNamespace(), nullptr);
    // The arguments select a template with no page, or none that can be told,
    // so the primary template may have another member of that name
    if (!hasSource)
    {
        if (Symbol const* member = findMemberWithUrl(c, config, I, *parent))
        {
            return member;
        }
    }
    return parent;
}

} // mrdocs::hbs
