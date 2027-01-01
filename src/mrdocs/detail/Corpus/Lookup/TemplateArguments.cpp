//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "TemplateArguments.hpp"
#include "../../ParseRef/ParseRefChars.hpp"
#include <mrdocs/Support/Error/Expected.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::detail {

std::string
joinOutermostFirst(std::vector<std::string_view> const& innermostFirst)
{
    std::string result;
    for (auto it = innermostFirst.rbegin(); it != innermostFirst.rend(); ++it)
    {
        result += result.empty() ? "" : "::";
        result += *it;
    }
    return result;
}

Polymorphic<Name>
makeQualifiedName(
    std::string_view const qualified,
    std::vector<Polymorphic<TArg>>* const args)
{
    Optional<Polymorphic<Name>> prefix;
    std::size_t first = 0;
    while (true)
    {
        std::size_t const end = qualified.find("::", first);
        bool const last = end == std::string_view::npos;
        Polymorphic<Name> name = last && args
            ? Polymorphic<Name>(std::in_place_type<SpecializationName>)
            : Polymorphic<Name>(std::in_place_type<IdentifierName>);
        name->Identifier = qualified.substr(first, last ? end : end - first);
        name->Prefix = std::move(prefix);
        if (last && args)
        {
            name->asSpecialization().TemplateArgs = std::move(*args);
        }
        if (last)
        {
            return name;
        }
        prefix = std::move(name);
        first = end + 2;
    }
}

namespace {

/*  A template parameter bound to the argument written for it, or to a pack of them. */
struct Binding
{
    /*  The name of the parameter, such as `T`. It points into `TParam::Name`. */
    std::string_view name;

    /*  The argument of the parameter, or the first of a pack. It points into the argument list. */
    Polymorphic<TArg> const* first;

    /*  The number of arguments the parameter stands for, 1 unless it is a pack. */
    std::size_t count;

    /*  Whether the parameter is a pack. */
    bool pack;

    /*  Bind a parameter by name to `count` arguments from `first`. */
    Binding(
        std::string_view name_,
        Polymorphic<TArg> const* first_,
        std::size_t count_ = 1,
        bool pack_ = false)
        : name(name_)
        , first(first_)
        , count(count_)
        , pack(pack_)
    {
    }
};

/*  The bindings of the parameters of one template, searched by name. */
using Substitution = std::vector<Binding>;

/*  Replace the template parameters in `type` by what each stands for. */
void substituteType(Polymorphic<Type>& type, Substitution const& values);

/*  Replace the template parameters in a list of arguments by what each stands for. */
void
substituteArgs(
    std::vector<Polymorphic<TArg>>& args, Substitution const& values);

/*  Replace the template parameters in the arguments of `name` and of its prefixes. */
void
substituteName(Name& name, Substitution const& values)
{
    if (name.isSpecialization())
    {
        substituteArgs(name.asSpecialization().TemplateArgs, values);
    }
    if (name.Prefix)
    {
        substituteName(**name.Prefix, values);
    }
}

/*  Return the binding of the parameter named `name`, or null. */
Binding const*
bindingOf(std::string_view name, Substitution const& values)
{
    for (Binding const& binding: values)
    {
        if (binding.name == name)
        {
            return &binding;
        }
    }
    return nullptr;
}

/*  Return the binding of the bare template parameter that `type` names, or null.

    `T` is bare; `lib::T` and `box<T>` are not.
*/
Binding const*
valueOf(Type const& type, Substitution const& values)
{
    MRDOCS_CHECK_OR(type.isNamed(), nullptr);
    Name const& name = *type.asNamed().Name;
    MRDOCS_CHECK_OR(!name.isSpecialization() && !name.Prefix, nullptr);
    return bindingOf(name.Identifier, values);
}

/*  Return the binding of the constant that is a template parameter alone, or null. */
Binding const*
valueOf(ConstantTArg const& constant, Substitution const& values)
{
    std::string_view text = constant.Value.Written;
    while (!text.empty() && text.front() == ' ')
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && text.back() == ' ')
    {
        text.remove_suffix(1);
    }
    MRDOCS_CHECK_OR(!text.empty(), nullptr);
    return bindingOf(text, values);
}

/*  Replace the parameters in a type by what they stand for.

    A bare parameter keeps its `const`, `volatile` and `...`, so `const T`
    with `T` as `int` is `const int`.
*/
void
substituteType(Polymorphic<Type>& type, Substitution const& values)
{
    if (Binding const* binding = valueOf(*type, values);
        binding && binding->count != 0 && (*binding->first)->isType())
    {
        Polymorphic<Type> replacement = (*binding->first)->asType().Type;
        replacement->IsConst = replacement->IsConst || type->IsConst;
        replacement->IsVolatile = replacement->IsVolatile || type->IsVolatile;
        replacement->IsPackExpansion =
            replacement->IsPackExpansion || type->IsPackExpansion;
        type = std::move(replacement);
        return;
    }
    switch (type->Kind)
    {
    case TypeKind::Named:
        substituteName(*type->asNamed().Name, values);
        break;
    case TypeKind::Pointer:
        substituteType(type->asPointer().PointeeType, values);
        break;
    case TypeKind::LValueReference:
        substituteType(type->asLValueReference().PointeeType, values);
        break;
    case TypeKind::RValueReference:
        substituteType(type->asRValueReference().PointeeType, values);
        break;
    case TypeKind::MemberPointer:
        substituteType(type->asMemberPointer().ParentType, values);
        substituteType(type->asMemberPointer().PointeeType, values);
        break;
    case TypeKind::Array:
        substituteType(type->asArray().ElementType, values);
        break;
    case TypeKind::Function:
        substituteType(type->asFunction().ReturnType, values);
        for (auto& parameter: type->asFunction().ParamTypes)
        {
            substituteType(parameter, values);
        }
        break;
    default:
        break;
    }
}

/*  Replace the parameters in a list of arguments by what they stand for.

    A pack gives all its arguments: `<T, Us...>` with `T` as `int` and `Us`
    as `char, bool` is `<int, char, bool>`.
*/
void
substituteArgs(
    std::vector<Polymorphic<TArg>>& args, Substitution const& values)
{
    std::vector<Polymorphic<TArg>> result;
    result.reserve(args.size());
    for (Polymorphic<TArg>& arg: args)
    {
        Binding const* binding = nullptr;
        bool pack = arg->IsPackExpansion;
        if (arg->isType())
        {
            Type const& type = *arg->asType().Type;
            if (!type.IsConst && !type.IsVolatile)
            {
                binding = valueOf(type, values);
            }
            pack = pack || type.IsPackExpansion;
        }
        else if (arg->isConstant())
        {
            binding = valueOf(arg->asConstant(), values);
        }
        if (binding && binding->pack)
        {
            // A pack stands for all the arguments that are left, without
            // the `...` that expands it
            for (std::size_t i = 0; i < binding->count; ++i)
            {
                result.push_back(binding->first[i]);
            }
            continue;
        }
        if (binding)
        {
            // A parameter alone stands for its argument, of any kind
            Polymorphic<TArg> value = *binding->first;
            value->IsPackExpansion = value->IsPackExpansion || pack;
            result.push_back(std::move(value));
            continue;
        }
        if (arg->isType())
        {
            substituteType(arg->asType().Type, values);
        }
        result.push_back(std::move(arg));
    }
    args = std::move(result);
}

// The keywords and the alternative tokens of C++23, which are not identifiers,
// and the type `size_t`
constexpr auto excludedNames = std::to_array<std::string_view>({
    "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor",
    "bool", "break", "case", "catch", "char", "char16_t", "char32_t",
    "char8_t", "class", "co_await", "co_return", "co_yield", "compl",
    "concept", "const", "const_cast", "consteval", "constexpr", "constinit",
    "continue", "decltype", "default", "delete", "do", "double",
    "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false",
    "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable",
    "namespace", "new", "noexcept", "not", "not_eq", "nullptr", "operator",
    "or", "or_eq", "private", "protected", "public", "register",
    "reinterpret_cast", "requires", "return", "short", "signed", "size_t",
    "sizeof", "static", "static_assert", "static_cast", "struct", "switch",
    "template", "this", "thread_local", "throw", "true", "try", "typedef",
    "typeid", "typename", "union", "unsigned", "using", "virtual", "void",
    "volatile", "wchar_t", "while", "xor", "xor_eq"});
static_assert(std::ranges::is_sorted(excludedNames));

} // (anon)

std::vector<Polymorphic<TArg>>
withDefaults(
    std::span<Polymorphic<TParam> const> const params,
    std::vector<Polymorphic<TArg>> args)
{
    for (std::size_t i = args.size(); i < params.size(); ++i)
    {
        TParam const& param = *params[i];
        if (param.IsParameterPack || !param.Default)
        {
            break;
        }
        Substitution values;
        for (std::size_t j = 0; j < i; ++j)
        {
            if (!params[j]->Name.empty())
            {
                values.emplace_back(params[j]->Name, &args[j]);
            }
        }
        std::vector<Polymorphic<TArg>> value{*param.Default};
        substituteArgs(value, values);
        args.push_back(std::move(value.front()));
    }
    return args;
}

Optional<Polymorphic<Type>>
expandAliasTemplate(
    std::span<Polymorphic<TParam> const> const params,
    Polymorphic<Type> const& aliased,
    std::vector<Polymorphic<TArg>> const& written)
{
    MRDOCS_CHECK_OR(!params.empty() && !aliased.valueless_after_move() &&
        aliased->isNamed(), std::nullopt);
    std::vector<Polymorphic<TArg>> const args = withDefaults(params, written);
    Substitution values;
    for (std::size_t i = 0; i < params.size(); ++i)
    {
        if (params[i]->IsParameterPack)
        {
            if (!params[i]->Name.empty())
            {
                values.emplace_back(
                    params[i]->Name,
                    args.data() + std::min(i, args.size()),
                    args.size() - std::min(i, args.size()),
                    true);
            }
            break;
        }
        if (i >= args.size())
        {
            break;
        }
        if (!params[i]->Name.empty())
        {
            values.emplace_back(params[i]->Name, &args[i]);
        }
    }
    Polymorphic<Type> type = aliased;
    substituteType(type, values);
    return type;
}

std::vector<std::string_view>
tokensOf(std::string_view const text)
{
    std::vector<std::string_view> tokens;
    for (std::size_t i = 0; i < text.size();)
    {
        if (std::isspace(static_cast<unsigned char>(text[i])))
        {
            ++i;
            continue;
        }
        std::size_t end = i + 1;
        if (isIdentifierContinuation(text[i]))
        {
            while (end < text.size() && isIdentifierContinuation(text[end]))
            {
                ++end;
            }
        }
        else if (text.substr(i).starts_with("::"))
        {
            end = i + 2;
        }
        std::string_view const token = text.substr(i, end - i);
        i = end;
        bool const isGlobal = token == "::" && (tokens.empty() ||
            (tokens.back() != ">" &&
             !isIdentifierContinuation(tokens.back().front())));
        if (token != "template" && !isGlobal)
        {
            tokens.push_back(token);
        }
    }
    return tokens;
}

std::vector<std::string_view>
identifiersInExpression(std::string_view const expression)
{
    std::vector<std::string_view> identifiers;
    for (std::size_t i = 0; i < expression.size(); )
    {
        if (!isIdentifierContinuation(expression[i]))
        {
            ++i;
            continue;
        }
        std::size_t const first = i;
        while (i < expression.size() && isIdentifierContinuation(expression[i]))
        {
            ++i;
        }
        std::string_view const word = expression.substr(first, i - first);
        if (isIdentifierStart(word.front()) &&
            !std::ranges::binary_search(excludedNames, word) &&
            std::ranges::find(identifiers, word) == identifiers.end())
        {
            identifiers.push_back(word);
        }
    }
    return identifiers;
}

std::string
argumentsKey(std::vector<Polymorphic<TArg>> const& args)
{
    std::string result;
    for (Polymorphic<TArg> const& arg: args)
    {
        std::string const text = toString(*arg);
        std::vector<std::string_view> const tokens = tokensOf(text);
        for (std::size_t i = 0; i < tokens.size(); ++i)
        {
            // A qualification is a `::` and the word that touches it: the
            // `const` of `const ::a` qualifies nothing
            bool const qualifies = i + 1 < tokens.size() &&
                tokens[i + 1] == "::" &&
                isIdentifierContinuation(tokens[i].front()) &&
                tokens[i].data() + tokens[i].size() == tokens[i + 1].data();
            if (tokens[i] != "::" && !qualifies)
            {
                result += tokens[i];
            }
        }
        result += ',';
    }
    return result;
}

} // mrdocs::detail
