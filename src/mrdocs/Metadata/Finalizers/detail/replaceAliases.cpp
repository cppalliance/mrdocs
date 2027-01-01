//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "replaceAliases.hpp"
#include "../../../detail/ParseRef/ParseRefChars.hpp"
#include "forEachNested.hpp"
#include <mrdocs/ADT/Overload.hpp>
#include <mrdocs/Metadata.hpp>
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs::detail {

namespace {

// Add the `const` and `volatile` of an alias to the type it names
//
// With `using P = int*`, the type `P const` is `int* const`.
//
// With `using R = int&`, the type `R const` is `int&`, and not `int const&`:
// the `const` is for the reference, and C++ ignores it there.
//
// With `using A = int[2]`, the type `A const` is `int const[2]`, since the
// qualifiers of an array are those of its elements.
void
addQualifiers(Type& type, Type const& alias)
{
    if (type.isArray())
    {
        addQualifiers(*type.asArray().ElementType, alias);
        return;
    }
    MRDOCS_CHECK_OR(
        !type.isLValueReference() &&
        !type.isRValueReference() &&
        !type.isFunction());
    type.IsConst |= alias.IsConst;
    type.IsVolatile |= alias.IsVolatile;
}

// Whether a text has a name as a whole identifier
//
// The text `sizeof(T)` has the name `T`, and `sizeof(Type)` does not.
bool
hasIdentifier(std::string_view const text, std::string_view const name)
{
    MRDOCS_CHECK_OR(!name.empty(), false);
    for (std::size_t pos = text.find(name); pos != std::string_view::npos;
         pos = text.find(name, pos + 1))
    {
        std::size_t const end = pos + name.size();
        if ((pos == 0 || !isIdentifierContinuation(text[pos - 1])) &&
            (end == text.size() || !isIdentifierContinuation(text[end])))
        {
            return true;
        }
    }
    return false;
}

// Whether a text has the name of a template parameter
bool
namesParameter(
    std::string_view const text,
    std::vector<Polymorphic<TParam>> const& params)
{
    return std::ranges::any_of(params, [&](Polymorphic<TParam> const& param)
    {
        return hasIdentifier(text, param->Name);
    });
}

// Whether an object names a template parameter in a place other than a type
//
// With the parameter `T`, these are the types `T[sizeof(T)]`, `decltype(T())`
// and `typename T::type`. The corpus has only the text of the expressions, so
// a text with the name of a parameter counts. In `other::T<T>`, the first `T`
// is a class of the corpus, so it does not count.
//
// The types inside the object are not checked: `box<T>*` gives false.
template <class Object>
bool
hasExpressionOf(
    Object const& object, std::vector<Polymorphic<TParam>> const& params)
{
    bool found = false;
    auto const onText = [&](std::string const& text)
    {
        found = found || namesParameter(text, params);
    };
    // `NoexceptInfo` does not describe its members
    auto const onNoexcept = [&](NoexceptInfo const& info)
    {
        onText(info.Operand);
    };
    auto const onName = [&](Polymorphic<Name> const& last)
    {
        for (Name const* name = &*last; name;
             name = name->Prefix ? &**name->Prefix : nullptr)
        {
            if (name->id == SymbolID::invalid)
            {
                onText(name->Identifier);
            }
            MRDOCS_CHECK_OR_CONTINUE(name->isSpecialization());
            for (Polymorphic<TArg> const& arg :
                name->asSpecialization().TemplateArgs)
            {
                visit(*arg, [&](auto const& argument)
                {
                    found = found || hasExpressionOf(argument, params);
                });
            }
        }
    };
    forEachNested<
        std::string, NoexceptInfo, Polymorphic<Name>, Polymorphic<Type>>(
        object, Overload{
            onText, onNoexcept, onName, [](Polymorphic<Type> const&) {}});
    return found;
}

// Put template arguments in the place of the parameters in a type
//
// With `T` as the parameter and `int` as the argument, `T const*` becomes
// `int const*`.
//
// `args` has a type for each parameter, or null when the parameter cannot be
// replaced. The result is false when the type has such a parameter, or has one
// in a place other than a type, such as the `T` of `T::type`.
bool
replaceParameters(
    Polymorphic<Type>& type,
    std::vector<Polymorphic<TParam>> const& params,
    std::vector<Polymorphic<Type> const*> const& args)
{
    if (type->isNamed())
    {
        Name const& name = *type->asNamed().Name;
        auto const param = std::ranges::find(
            params, name.Identifier,
            [](Polymorphic<TParam> const& p) { return p->Name; });
        if (param != params.end() && name.isIdentifier() && !name.Prefix &&
            name.id == SymbolID::invalid)
        {
            Polymorphic<Type> const* const written = args[param - params.begin()];
            MRDOCS_CHECK_OR(written, false);
            Polymorphic<Type> arg(*written);
            addQualifiers(*arg, *type);
            type = std::move(arg);
            return true;
        }
    }
    bool replaced = true;
    visit(*type, [&](auto& object)
    {
        replaced = !hasExpressionOf(object, params);
        forEachNested<Polymorphic<Type>>(
            object, [&](Polymorphic<Type>& nested)
        {
            replaced = replaced && replaceParameters(nested, params, args);
        });
    });
    return replaced;
}

// Return the type that an alias names, or nothing when `type` is no alias
//
// With `using I = int`, the type `I const` gives `int const`. With
// `template<class T> using P = T*`, the type `P<int>` gives `int*`.
//
// An alias template gives nothing when its type cannot be written with the
// arguments, as in `template<class T> using V = typename T::type`.
Optional<Polymorphic<Type>>
aliasedType(Corpus const& corpus, Type const& type)
{
    MRDOCS_CHECK_OR(type.isNamed(), std::nullopt);
    Optional<TypedefSymbol const&> const alias =
        corpus.get<TypedefSymbol>(type.namedSymbol());
    MRDOCS_CHECK_OR(alias, std::nullopt);
    Polymorphic<Type> aliased = alias->Type;
    if (alias->Template)
    {
        Name const& name = *type.asNamed().Name;
        MRDOCS_CHECK_OR(name.isSpecialization(), std::nullopt);
        auto const& params = alias->Template->Params;
        auto const& args = name.asSpecialization().TemplateArgs;
        // A constant, a pack, a template and a default argument that is not
        // written stay null. The alias can still be replaced when its type
        // does not have the parameter: `template<int N> using fixed = box<int>`
        std::vector<Polymorphic<Type> const*> types(params.size());
        for (std::size_t i = 0; i < std::min(params.size(), args.size()); ++i)
        {
            if (params[i]->isType() && !params[i]->IsParameterPack &&
                args[i]->isType() && !args[i]->IsPackExpansion)
            {
                types[i] = &args[i]->asType().Type;
            }
        }
        MRDOCS_CHECK_OR(
            replaceParameters(aliased, params, types), std::nullopt);
    }
    addQualifiers(*aliased, type);
    aliased->IsPackExpansion |= type.IsPackExpansion;
    return aliased;
}

// Replace every alias in a type that is inside other aliases
//
// `replaced` has the aliases that this type is inside of. With `using I = int`
// and `using J = box<I>`, a type `J` becomes `box<I>`, and then its argument
// `I` has `J` in the list.
//
// Two source files can declare the same aliases the other way around, and in
// the corpus `I` and `J` can then name each other:
//
//     typedef int I; typedef box<I> J;  // a.cpp
//     typedef int J; typedef box<J> I;  // b.cpp
//
// An alias that is already in the list stays, so the replacement ends.
void
replaceAliasesInside(
    Corpus const& corpus,
    Polymorphic<Type>& type,
    std::vector<Polymorphic<Type>>& replaced)
{
    std::size_t const outer = replaced.size();
    auto const isReplaced = [&](Polymorphic<Type> const& other)
    {
        // Two types can have one text and name different symbols
        return other->namedSymbol() == type->namedSymbol() && other == type;
    };
    while (std::ranges::none_of(replaced, isReplaced))
    {
        Optional<Polymorphic<Type>> aliased = aliasedType(corpus, *type);
        MRDOCS_CHECK_OR_BREAK(aliased);
        replaced.push_back(std::exchange(type, *std::move(aliased)));
    }
    visit(*type, [&](auto& object)
    {
        forEachNested<Polymorphic<Type>>(
            object, [&](Polymorphic<Type>& nested)
        {
            replaceAliasesInside(corpus, nested, replaced);
        });
    });
    replaced.erase(replaced.begin() + outer, replaced.end());
}

} // (anon)

void
replaceAliases(Corpus const& corpus, Polymorphic<Type>& type)
{
    std::vector<Polymorphic<Type>> replaced;
    replaceAliasesInside(corpus, type, replaced);
}

} // mrdocs::detail
