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
nameWithTemplateArguments(Symbol const& symbol)
{
    std::string result = symbol.Name;
    visit(symbol, [&](auto const& object)
    {
        if constexpr (requires { object.Template; })
        {
            // An explicit specialization with no arguments, `list<>`, has the
            // brackets as well, which tell it from the primary template
            if (object.Template &&
                (!object.Template->Args.empty() ||
                 object.Template->Params.empty()))
            {
                result += '<';
                bool first = true;
                for (Polymorphic<TArg> const& arg : object.Template->Args)
                {
                    result += first ? "" : ", ";
                    result += toString(*arg);
                    first = false;
                }
                result += '>';
            }
        }
    });
    return result;
}

std::string
qualifiedNameWithTemplateArguments(
    Corpus const& corpus, Symbol const& symbol)
{
    if (symbol.id == SymbolID::global)
    {
        return {};
    }
    std::string result;
    if (Optional<Symbol const&> const parent = corpus.get(symbol.Parent))
    {
        result = qualifiedNameWithTemplateArguments(corpus, *parent);
        if (!result.empty())
        {
            result += "::";
        }
    }
    result += nameWithTemplateArguments(symbol);
    return result;
}

std::string
baseClassAsText(Corpus const& corpus, BaseInfo const& base)
{
    MRDOCS_ASSERT(!base.Type.valueless_after_move());
    Polymorphic<Type> type = base.Type;
    Optional<Symbol const&> found = corpus.get(type->namedSymbol());
    while (found && found->isTypedef() && !found->asTypedef().Template)
    {
        Polymorphic<Type> const& aliased = found->asTypedef().Type;
        MRDOCS_ASSERT(!aliased.valueless_after_move());
        Optional<Symbol const&> const next = corpus.get(aliased->namedSymbol());
        if (!next)
        {
            break;
        }
        type = aliased;
        found = next;
    }
    // With `using B = box<int> const`, the base class `B` is `box<int>`
    type->IsConst = false;
    type->IsVolatile = false;
    std::string const text = toString(*type);
    MRDOCS_CHECK_OR(found, text);
    if (text.find('<') == std::string::npos)
    {
        return qualifiedNameWithTemplateArguments(corpus, *found);
    }

    // The text is written as in the source. It is qualified with the scope
    // of the outermost name it starts with, which is one of the scopes
    // the class it names is declared in.
    std::size_t end = text.find_first_of("<:");
    std::string_view const first = std::string_view(text).substr(0, end);
    for (Optional<Symbol const&> outer = found; outer;
        outer = corpus.get(outer->Parent))
    {
        if (outer->Name == first)
        {
            Optional<Symbol const&> const parent = corpus.get(outer->Parent);
            std::string const scope = parent
                ? qualifiedNameWithTemplateArguments(corpus, *parent)
                : std::string();
            return scope.empty() ? text : scope + "::" + text;
        }
    }
    return text;
}

} // mrdocs::detail
