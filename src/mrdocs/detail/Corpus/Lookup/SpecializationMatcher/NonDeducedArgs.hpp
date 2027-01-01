//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_SPECIALIZATIONMATCHER_NONDEDUCEDARGS_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_SPECIALIZATIONMATCHER_NONDEDUCEDARGS_HPP

#include "../TemplateArguments.hpp"
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <algorithm>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace mrdocs::detail {

/*  Return whether the arguments of a specialization are its own parameters, in order.

    @code{.cpp}
    template <class T, class U> struct pair;
    template <class T, class U> requires (sizeof(T) > 4) struct pair<T, U>;
    template <class T, class U> struct pair<T*, U>;
    @endcode
    It is true for `pair<T, U>` and false for `pair<T*, U>`. The first one
    differs from the primary template only by its constraint, so any arguments
    match it, and they do not tell whether it applies.

    @param params The template parameters of the specialization.
    @param pattern The arguments of the specialization.
    @param primary The parameters of the primary template, or null when it is
    unknown.
*/
inline bool
namesOnlyItsParameters(
    std::span<Polymorphic<TParam> const> const params,
    std::vector<Polymorphic<TArg>> const& pattern,
    std::span<Polymorphic<TParam> const> const* primary)
{
    MRDOCS_CHECK_OR(!params.empty() &&
        pattern.size() == params.size() &&
        (!primary || pattern.size() == primary->size()), false);
    for (std::size_t i = 0; i < pattern.size(); ++i)
    {
        if (pattern[i]->isConstant())
        {
            MRDOCS_CHECK_OR(!params[i]->Name.empty() &&
                trim(pattern[i]->asConstant().Value.Written, " ") ==
                    params[i]->Name, false);
            continue;
        }
        MRDOCS_CHECK_OR(pattern[i]->isType(), false);
        Type const& type = *pattern[i]->asType().Type;
        MRDOCS_CHECK_OR(type.isNamed() && !type.IsConst && !type.IsVolatile,
            false);
        Name const& name = *type.asNamed().Name;
        MRDOCS_CHECK_OR(!name.isSpecialization() && !name.Prefix &&
            !params[i]->Name.empty() &&
            name.Identifier == params[i]->Name, false);
    }
    return true;
}

/*  Finds the arguments of a partial specialization that C++ cannot deduce a parameter from.

    @code{.cpp}
    template <class...> using void_t = void;
    template <class T> struct box;

    template <class T, class U = void> struct has_item;
    template <class T> struct has_item<T, void_t<typename T::item>>;
    template <class T> struct has_item<T*, box<T>>;

    template <int N, int M> struct next;
    template <int N> struct next<N, N + 1>;
    @endcode
    The call operator gives one flag per argument, true when C++ cannot deduce a
    parameter from it:

    | Specialization                          | Flags        |
    |-----------------------------------------|--------------|
    | `has_item<T, void_t<typename T::item>>` | false, true  |
    | `has_item<T*, box<T>>`                  | false, false |
    | `next<N, N + 1>`                        | false, true  |

    The type `int` matches the `T` of the first one, but `int::item` does not
    exist, so C++ does not use it for `has_item<int>`. MrDocs cannot check that.
    With the flag, it knows that the specialization may not apply.
*/
class NonDeducedArgs
{
    /*  The template parameters of the specialization, which must outlive this object. */
    std::span<Polymorphic<TParam> const> params_;

    /*  Returns whether a qualified name is the name of a class. It must outlive this object.

        It is true for the class template `box`, and false for the alias
        template `void_t`.
    */
    std::function<bool(std::string const&)> const& isRecord_;

public:
    NonDeducedArgs(
        std::span<Polymorphic<TParam> const> const params,
        std::function<bool(std::string const&)> const& isRecord)
        : params_(params)
        , isRecord_(isRecord)
    {
    }

    /*  Return one flag per argument, true when C++ cannot deduce a parameter from it. */
    std::vector<bool>
    operator()(std::vector<Polymorphic<TArg>> const& pattern) const
    {
        std::vector<bool> result;
        for (auto const& arg: pattern)
        {
            result.push_back(nonDeduced(*arg));
        }
        return result;
    }

private:
    /*  Return whether a text is the name of a template parameter. */
    bool
    isParam(std::string_view const identifier) const
    {
        return std::ranges::any_of(params_, [&](auto const& param)
        {
            return !param->Name.empty() && param->Name == identifier;
        });
    }

    /*  Return whether a parameter is in a name, its scopes or its arguments, as in `box<T>::item`. */
    bool
    mentions(Name const& name) const
    {
        for (Name const* n = &name; n; )
        {
            if (!n->Prefix && isParam(n->Identifier))
            {
                return true;
            }
            if (n->isSpecialization())
            {
                for (auto const& arg: n->asSpecialization().TemplateArgs)
                {
                    if (mentions(*arg))
                    {
                        return true;
                    }
                }
            }
            n = n->Prefix ? &**n->Prefix : nullptr;
        }
        return false;
    }

    /*  Return whether a parameter is in a type, as in `T const*` or `int (*)(T)`. */
    bool
    mentions(Type const& type) const
    {
        switch (type.Kind)
        {
        case TypeKind::Named:
            return mentions(*type.asNamed().Name);
        case TypeKind::Pointer:
            return mentions(*type.asPointer().PointeeType);
        case TypeKind::LValueReference:
            return mentions(*type.asLValueReference().PointeeType);
        case TypeKind::RValueReference:
            return mentions(*type.asRValueReference().PointeeType);
        case TypeKind::MemberPointer:
            return mentions(*type.asMemberPointer().ParentType) ||
                mentions(*type.asMemberPointer().PointeeType);
        case TypeKind::Array:
            return mentions(*type.asArray().ElementType);
        case TypeKind::Function:
            return mentions(*type.asFunction().ReturnType) ||
                std::ranges::any_of(type.asFunction().ParamTypes,
                    [&](auto const& p) { return mentions(*p); });
        default:
            return false;
        }
    }

    /*  Return whether a parameter is in the text of an expression, as `N` is in `(N > 1)`. */
    bool
    mentions(std::string_view expression) const
    {
        return std::ranges::any_of(identifiersInExpression(expression),
            [&](std::string_view const identifier)
            {
                return isParam(identifier);
            });
    }

    /*  Return whether a parameter is in a template argument. */
    bool
    mentions(TArg const& arg) const
    {
        if (arg.isType())
        {
            return mentions(*arg.asType().Type);
        }
        return arg.isConstant() && mentions(arg.asConstant().Value.Written);
    }

    /*  Return whether C++ cannot deduce a parameter that is in a name.

        @li For `T::item`, it cannot, because `T` is before a `::`.
        @li For `void_t<T>`, it cannot, because `void_t` is not a class template.
        @li For `box<T>`, it can. For `box<void_t<T>>`, it cannot, because of the
        argument.
    */
    bool
    nonDeduced(Name const& name) const
    {
        // C++ deduces nothing from the scopes of a name
        for (Name const* p = name.Prefix ? &**name.Prefix : nullptr; p;
             p = p->Prefix ? &**p->Prefix : nullptr)
        {
            if (mentions(*p))
            {
                return true;
            }
        }
        MRDOCS_CHECK_OR(name.isSpecialization(), false);
        auto const& args = name.asSpecialization().TemplateArgs;
        MRDOCS_CHECK_OR(std::ranges::any_of(args,
            [&](auto const& a) { return mentions(*a); }), false);
        std::vector<std::string_view> parts;
        for (Name const* n = &name; n; n = n->Prefix ? &**n->Prefix : nullptr)
        {
            parts.push_back(n->Identifier);
        }
        bool const templateParameter =
            !name.Prefix && isParam(name.Identifier);
        if (!templateParameter && !isRecord_(joinOutermostFirst(parts)))
        {
            return true;
        }
        return std::ranges::any_of(args,
            [&](auto const& a) { return nonDeduced(*a); });
    }

    /*  Return whether C++ cannot deduce a parameter that is in a type, as in `void_t<T>*`. */
    bool
    nonDeduced(Type const& type) const
    {
        switch (type.Kind)
        {
        case TypeKind::Named:
            return nonDeduced(*type.asNamed().Name);
        case TypeKind::Pointer:
            return nonDeduced(*type.asPointer().PointeeType);
        case TypeKind::LValueReference:
            return nonDeduced(*type.asLValueReference().PointeeType);
        case TypeKind::RValueReference:
            return nonDeduced(*type.asRValueReference().PointeeType);
        case TypeKind::MemberPointer:
            return nonDeduced(*type.asMemberPointer().ParentType) ||
                nonDeduced(*type.asMemberPointer().PointeeType);
        case TypeKind::Array:
            return nonDeduced(*type.asArray().ElementType);
        case TypeKind::Function:
            return nonDeduced(*type.asFunction().ReturnType) ||
                std::ranges::any_of(type.asFunction().ParamTypes,
                    [&](auto const& p) { return nonDeduced(*p); });
        default:
            return false;
        }
    }

    /*  Return whether C++ cannot deduce a parameter in an argument, as in `N + 1`. It can for `N`. */
    bool
    nonDeduced(TArg const& arg) const
    {
        if (arg.isConstant())
        {
            std::string_view const text =
                trim(arg.asConstant().Value.Written, " ");
            return mentions(text) && !isParam(text);
        }
        return arg.isType() && nonDeduced(*arg.asType().Type);
    }
};

} // mrdocs::detail

#endif
