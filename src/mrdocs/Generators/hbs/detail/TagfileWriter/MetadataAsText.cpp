//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "MetadataAsText.hpp"
#include "../../../../Metadata/Finalizers/detail/replaceAliases.hpp"
#include <algorithm>
#include <string_view>

namespace mrdocs::detail {

std::string
templateParameterAsText(
    TParam const& param, std::vector<Polymorphic<TParam>> const& allParams)
{
    std::string result;
    switch (param.Kind)
    {
    case TParamKind::Constant:
    {
        Type const& type = *param.asConstant().Type;
        // A type that is a member of a template parameter, as in
        // `T::type V`, is introduced by `typename`, as Doxygen writes it
        if (type.isNamed() && type.asNamed().Name->Prefix)
        {
            Name const* root = &*type.asNamed().Name;
            while (root->Prefix)
            {
                root = &**root->Prefix;
            }
            bool const dependent = std::ranges::any_of(allParams,
                [&](Polymorphic<TParam> const& other)
                {
                    return !other->Name.empty() &&
                        other->Name == root->Identifier;
                });
            result = dependent ? "typename " : "";
        }
        result += toString(type);
        break;
    }
    case TParamKind::Template:
        result = "template<> class";
        break;
    default:
        if (param.asType().Constraint)
        {
            result = toString(**param.asType().Constraint);
        }
        else
        {
            result = toString(param.asType().KeyKind);
        }
        break;
    }
    if (param.IsParameterPack)
    {
        result += "...";
    }
    if (!param.Name.empty())
    {
        result += ' ';
        result += param.Name;
    }
    return result;
}

std::string
functionParametersAsText(FunctionSymbol const& function)
{
    std::string result = "(";
    bool first = true;
    for (Param const& param: function.Params)
    {
        MRDOCS_ASSERT(!param.Type.valueless_after_move());
        if (!first)
        {
            result += ", ";
        }
        if (first && function.IsExplicitObjectMemberFunction)
        {
            result += "this ";
        }
        first = false;
        result += toString(
            *param.Type, param.Name ? std::string_view(*param.Name) : "");
    }
    if (function.IsVariadic)
    {
        result += first ? "..." : ", ...";
    }
    result += ")";
    if (function.IsConst)
    {
        result += " const";
    }
    if (function.IsVolatile)
    {
        result += " volatile";
    }
    if (function.RefQualifier != ReferenceKind::None)
    {
        result += ' ';
        result += toString(function.RefQualifier);
    }
    if (std::string const spec = toString(function.Noexcept); !spec.empty())
    {
        result += ' ';
        result += spec;
    }
    return result;
}

std::string
baseClassAsText(Corpus const& corpus, BaseInfo const& base)
{
    MRDOCS_ASSERT(!base.Type.valueless_after_move());
    Polymorphic<Type> type = base.Type;
    replaceAliases(corpus, type);
    Optional<Symbol const&> found = corpus.get(type->namedSymbol());
    if (!found)
    {
        type = base.Type;
        found = corpus.get(type->namedSymbol());
    }
    // With `using B = box<int> const`, the base class `B` is `box<int>`
    type->IsConst = false;
    type->IsVolatile = false;
    std::string const text = toString(*type);
    MRDOCS_CHECK_OR(found, text);
    if (text.find('<') == std::string::npos)
    {
        return corpus.qualifiedName(*found, {.templateArguments = true});
    }

    // The text is written as in the source. It is qualified with the scope
    // of the outermost name it starts with, which is one of the scopes
    // the class it names is declared in.
    std::size_t end = text.find_first_of("<:");
    std::string_view const first = std::string_view(text).substr(0, end);
    for (Optional<Symbol const&> outer = found; outer; )
    {
        if (outer->Name == first)
        {
            std::string result;
            if (outer->Parent && outer->Parent != SymbolID::global)
            {
                if (Optional<Symbol const&> parent = corpus.get(outer->Parent))
                {
                    result = corpus.qualifiedName(
                        *parent, {.templateArguments = true});
                    result += "::";
                }
            }
            return result + text;
        }
        outer = outer->Parent ? corpus.get(outer->Parent) : std::nullopt;
    }
    return text;
}

std::string
nameAsPotentiallyInlinedMemberOf(
    Corpus const& corpus, Symbol const& member, Symbol const& scope)
{
    if (member.Parent == scope.id)
    {
        return corpus.qualifiedName(member, {.templateArguments = true});
    }
    std::string result =
        corpus.qualifiedName(scope, {.templateArguments = true});
    if (!result.empty())
    {
        result += "::";
    }
    result += nameWithTemplateArguments(member);
    return result;
}

} // mrdocs::detail
