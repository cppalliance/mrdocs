//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../detail/Corpus/Lookup/TemplateArguments.hpp"
#include <mrdocs/Metadata/Name.hpp>
#include <mrdocs/Metadata/Template.hpp>
#include <mrdocs/Metadata/TArg.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <string>
#include <string_view>

namespace mrdocs {

namespace {

/*  Return whether a type, written back to text, is the text of a value.

    `traits<widget>::value` read as a type is the value
    `traits< widget >::value`, whatever the spacing.
*/
bool
isTextOfValue(Type const& type, std::string_view const value)
{
    std::string const text = toString(type);
    return detail::tokensOf(text) == detail::tokensOf(value);
}

} // (anon)

std::string
toString(
    TArg const& arg) noexcept
{
    return visit(arg, 
        []<typename T>(T const& t)
    {
        std::string result;
        if constexpr(T::isType())
        {
            MRDOCS_ASSERT(!t.Type.valueless_after_move());
            result += toString(*t.Type);
        }
        if constexpr(T::isConstant())
        {
            result += t.Value.Written;
        }
        if constexpr(T::isTemplate())
        {
            result += t.Name;
        }

        if(t.IsPackExpansion)
            result += "...";
        return result;
    });
}


void
merge(TemplateInfo& I, TemplateInfo&& Other)
{
    std::size_t const pn = std::min(I.Params.size(), Other.Params.size());
    for (std::size_t i = 0; i < pn; ++i)
    {
        MRDOCS_ASSERT(!I.Params[i].valueless_after_move());
        if (I.Params[i]->Kind != Other.Params[i]->Kind)
        {
            I.Params[i] = std::move(Other.Params[i]);
        }
        else
        {
            if (I.Params[i]->Name.empty())
            {
                I.Params[i]->Name = std::move(Other.Params[i]->Name);
            }
            if (!I.Params[i]->Default)
            {
                I.Params[i]->Default = std::move(Other.Params[i]->Default);
            }
        }
    }
    if (Other.Params.size() > pn)
    {
        I.Params.insert(
            I.Params.end(),
            std::make_move_iterator(Other.Params.begin() + pn),
            std::make_move_iterator(Other.Params.end()));
    }

    std::size_t const an = std::min(I.Args.size(), Other.Args.size());
    for (std::size_t i = 0; i < an; ++i)
    {
        MRDOCS_ASSERT(!I.Args[i].valueless_after_move());
        if (I.Args[i]->Kind != Other.Args[i]->Kind)
        {
            I.Args[i] = std::move(Other.Args[i]);
        }
    }
    if (Other.Args.size() > an)
    {
        I.Args.insert(
            I.Args.end(),
            std::make_move_iterator(Other.Args.begin() + an),
            std::make_move_iterator(Other.Args.end()));
    }

    if (I.Requires.Written.empty())
    {
        I.Requires = std::move(Other.Requires);
    }

    if (I.Primary == SymbolID::invalid)
    {
        I.Primary = Other.Primary;
    }
}


bool
isEqual(
    Polymorphic<TArg> const& lhs,
    Polymorphic<TArg> const& rhs,
    NameEquality const& sameName)
{
    if (lhs->Kind != rhs->Kind)
    {
        Polymorphic<TArg> const& constant = lhs->isConstant() ? lhs : rhs;
        Polymorphic<TArg> const& type = lhs->isConstant() ? rhs : lhs;
        return constant->isConstant() && type->isType() &&
            isTextOfValue(
                *static_cast<TypeTArg const&>(*type).Type,
                static_cast<ConstantTArg const&>(*constant).Value.Written);
    }
    if (lhs->isType())
    {
        return isEqual(
            static_cast<TypeTArg const&>(*lhs).Type,
            static_cast<TypeTArg const&>(*rhs).Type,
            sameName);
    }
    if (lhs->isConstant())
    {
        return trim(static_cast<ConstantTArg const&>(*lhs).Value.Written) ==
               trim(static_cast<ConstantTArg const&>(*rhs).Value.Written);
    }
    return false;
}

bool
isEqual(
    Polymorphic<TArg> const& lhs,
    Polymorphic<TArg> const& rhs)
{
    return isEqual(lhs, rhs, isSameName);
}

} // mrdocs
