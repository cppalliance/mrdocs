//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_SPECIALIZATIONMATCHER_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_SPECIALIZATIONMATCHER_HPP

#include "SpecializationMatcher/NonDeducedArgs.hpp"
#include "TemplateArguments.hpp"
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <mrdocs/detail/Corpus/FunctionSignature.hpp>
#include <mrdocs/detail/Corpus/TemplateSignature.hpp>
#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace mrdocs::detail {

/*  The functions of a lookup source that the matcher of specializations calls.

    `SpecializationMatcher.cpp` is compiled once per node type, and not once per
    source, so it calls the source through this class.

    @tparam Node The node type of the source.
*/
template <class Node>
class NodeReader
{
public:
    virtual ~NodeReader() = default;

    /*  Return the kind of a node. */
    virtual
    SymbolKind
    kind(Node node) const = 0;

    /*  Return the name of a node, without its scopes. */
    virtual
    std::string_view
    name(Node node) const = 0;

    /*  Return the scope of a node, which is empty for the global namespace. */
    virtual
    Node
    parent(Node node) const = 0;

    /*  Return the template signature of a node. Its `present` is false when the node is no template. */
    virtual
    TemplateSignature
    templ(Node node) const = 0;

    /*  Return the function signature of a node. Its `isFunction` is false when the node is none. */
    virtual
    FunctionSignature
    function(Node node) const = 0;

    /*  Return whether two names mean the same entity, when read from a context.

        With `namespace lib { struct widget; }` and `lib` as the context,
        `widget` and `lib::widget` are the same.
    */
    virtual
    bool
    isSameEntity(Name const& a, Name const& b, Node context) const = 0;
};

/*  Compares template arguments with the arguments of a specialization.

    @code{.cpp}
    template <class T, class U> struct box;
    template <class T> struct box<T*, void>;
    template <class T> struct box<T, T>;
    @endcode
    With `lib` as the scope of `box`, the parameter `T` and the arguments
    `T*, void` of the first specialization:
    @code{.cpp}
    SpecializationMatcher<Node> matcher(lookup, lib);
    bool const isMatch = matcher.matches(parameters, patterns, arguments);
    @endcode

    | Arguments    | `box<T*, void>`    | `box<T, T>`                 |
    |--------------|--------------------|-----------------------------|
    | `int*, void` | true, `T` is `int` | false, `T` cannot be both   |
    | `int, int`   | false              | true, `T` is `int`          |

    A parameter stands for any argument, and for the same one everywhere. A pack
    at the end, such as `Ts...`, stands for all the arguments that are left.

    `pickFromSet` chooses one of the specializations that match.

    @tparam Node The node type of the source.
*/
template <class Node>
class SpecializationMatcher
{
    /*  The argument that each template parameter stands for. */
    using Bindings = std::map<std::string, Polymorphic<TArg>, std::less<>>;

    /*  The source of the names, which must outlive the matcher. */
    NodeReader<Node> const& lookup_;

    /*  The scope of the specializations, which their arguments are read from. */
    Node context_;

    /*  The template parameters of the specialization that is being compared. */
    std::span<Polymorphic<TParam> const> wildcards_;

public:

    /*  Construct the matcher of the specializations of one scope.

        @param lookup The source of the names.
        @param context The scope of the specializations, which their arguments are
        read from.
    */
    SpecializationMatcher(NodeReader<Node> const& lookup, Node const context)
        : lookup_(lookup)
        , context_(context)
    {
    }

    /*  Return whether template arguments match the arguments of a specialization.

        @param parameters The template parameters of the specialization.
        @param patterns The arguments of the specialization.
        @param written The template arguments to compare.
        @param loose One flag per argument of `patterns`, or null. An argument
        with a true flag matches anything.
        @param prefix Whether to compare only the first arguments, up to the end
        of the shorter list. A tagfile can leave out default arguments.
    */
    bool
    matches(
        std::span<Polymorphic<TParam> const> const parameters,
        std::vector<Polymorphic<TArg>> const& patterns,
        std::vector<Polymorphic<TArg>> const& written,
        std::vector<bool> const* loose = nullptr,
        bool const prefix = false)
    {
        wildcards_ = parameters;
        Bindings bindings;
        if (prefix)
        {
            std::size_t const n = std::min(patterns.size(), written.size());
            std::vector<Polymorphic<TArg>> const p(
                patterns.begin(), patterns.begin() + n);
            std::vector<Polymorphic<TArg>> const w(
                written.begin(), written.begin() + n);
            return matchArgs(p, w, bindings, loose);
        }
        return matchArgs(patterns, written, bindings, loose);
    }

private:
    /*  Return whether two names mean the same entity in the scope of the specializations. */
    bool
    sameName(Name const& a, Name const& b) const
    {
        return lookup_.isSameEntity(a, b, context_);
    }

    /*  Return whether two arguments are the same. A value and a type with the same text are too. */
    bool
    isSameArg(
        Polymorphic<TArg> const& a, Polymorphic<TArg> const& b) const
    {
        return isEqual(a, b, [&](Name const& x, Name const& y)
        {
            return sameName(x, y);
        });
    }

    /*  Return the name of the template parameter that has a text as its name, or null. */
    std::string const*
    wildcardNamed(std::string_view const text) const
    {
        for (auto const& param: wildcards_)
        {
            if (!param->Name.empty() && param->Name == text)
            {
                return &param->Name;
            }
        }
        return nullptr;
    }

    /*  Return the name of the parameter that a type is, or null. `T` is one, and `T*` is not. */
    std::string const*
    wildcardName(Type const& type) const
    {
        MRDOCS_CHECK_OR(!wildcards_.empty() && type.isNamed(), nullptr);
        Name const& name = *type.asNamed().Name;
        MRDOCS_CHECK_OR(!name.isSpecialization() && !name.Prefix, nullptr);
        return wildcardNamed(name.Identifier) ? &name.Identifier : nullptr;
    }

    /*  Return the name of the parameter that a constant argument is, or null.

        With `template <int N> struct same<N, N>;`, the argument `N` is a constant
        with the text `N`.
    */
    std::string const*
    wildcardName(TArg const& arg) const
    {
        MRDOCS_CHECK_OR(arg.isConstant(), nullptr);
        return wildcardNamed(trim(arg.asConstant().Value.Written, " "));
    }

    /*  Bind a template template parameter to the template that a name has, without its arguments.

        @code{.cpp}
        template <class T> struct alloc;
        template <class T, template <class> class C> struct is_alloc;
        template <class T, template <class> class C> struct is_alloc<C<T>, C>;
        @endcode
        For `is_alloc<alloc<int>, alloc>`, the parameter `C` is `alloc` in both
        arguments. With the arguments of `alloc<int>`, the two would differ.
    */
    bool
    bindTemplate(
        std::string const& parameter,
        Name const& written,
        Bindings& bindings) const
    {
        Polymorphic<Name> bare(std::in_place_type<IdentifierName>);
        bare->id = written.id;
        bare->Identifier = written.Identifier;
        bare->Prefix = written.Prefix;
        Polymorphic<Type> type(std::in_place_type<NamedType>);
        type->asNamed().Name = std::move(bare);
        Polymorphic<TArg> arg(std::in_place_type<TypeTArg>);
        arg->asType().Type = std::move(type);
        return bind(parameter, arg, bindings);
    }

    /*  Bind a parameter to an argument. Return false when it already has another one.

        With `template <int N> struct same<N, N>;`, it is false for the `4` of
        `same<3, 4>`, because `N` is 3.
    */
    bool
    bind(
        std::string const& name,
        Polymorphic<TArg> const& arg,
        Bindings& bindings) const
    {
        auto const [it, inserted] = bindings.try_emplace(name, arg);
        return inserted || isSameArg(it->second, arg);
    }

    /*  Return whether a type matches a type in the arguments of a specialization.

        The type `int const*` matches `T*`, and binds `T` to `int const`.
    */
    bool
    matchType(
        Polymorphic<Type> const& pattern,
        Polymorphic<Type> const& written,
        Bindings& bindings) const
    {
        if (std::string const* name = wildcardName(*pattern))
        {
            // For `T const` and `int const volatile`, `T` stands for
            // `int volatile`
            MRDOCS_CHECK_OR(!pattern->IsConst || written->IsConst, false);
            MRDOCS_CHECK_OR(
                !pattern->IsVolatile || written->IsVolatile, false);
            Polymorphic<Type> rest = written;
            rest->IsConst = written->IsConst && !pattern->IsConst;
            rest->IsVolatile = written->IsVolatile && !pattern->IsVolatile;
            Polymorphic<TArg> arg(std::in_place_type<TypeTArg>);
            arg->asType().Type = std::move(rest);
            return bind(*name, arg, bindings);
        }
        MRDOCS_CHECK_OR(pattern->Kind == written->Kind, false);
        MRDOCS_CHECK_OR(pattern->IsConst == written->IsConst, false);
        MRDOCS_CHECK_OR(pattern->IsVolatile == written->IsVolatile, false);
        switch (pattern->Kind)
        {
        case TypeKind::Pointer:
            return matchType(
                pattern->asPointer().PointeeType,
                written->asPointer().PointeeType, bindings);
        case TypeKind::LValueReference:
            return matchType(
                pattern->asLValueReference().PointeeType,
                written->asLValueReference().PointeeType, bindings);
        case TypeKind::RValueReference:
            return matchType(
                pattern->asRValueReference().PointeeType,
                written->asRValueReference().PointeeType, bindings);
        case TypeKind::MemberPointer:
            return matchType(
                pattern->asMemberPointer().ParentType,
                written->asMemberPointer().ParentType, bindings) &&
                matchType(
                    pattern->asMemberPointer().PointeeType,
                    written->asMemberPointer().PointeeType, bindings);
        case TypeKind::Array:
            return pattern->asArray().Bounds.Written ==
                    written->asArray().Bounds.Written &&
                matchType(
                    pattern->asArray().ElementType,
                    written->asArray().ElementType, bindings);
        case TypeKind::Named:
        {
            Name const& p = *pattern->asNamed().Name;
            Name const& w = *written->asNamed().Name;
            if (p.isSpecialization() && w.isSpecialization() &&
                !p.Prefix && wildcardNamed(p.Identifier))
            {
                // For `C<T>` and `alloc<int>`, `C` is a template template
                // parameter, and stands for `alloc`
                return bindTemplate(p.Identifier, w, bindings) &&
                    matchArgs(
                        p.asSpecialization().TemplateArgs,
                        w.asSpecialization().TemplateArgs, bindings);
            }
            MRDOCS_CHECK_OR(sameName(p, w), false);
            MRDOCS_CHECK_OR(
                p.isSpecialization() == w.isSpecialization(), false);
            return !p.isSpecialization() ||
                matchArgs(
                    p.asSpecialization().TemplateArgs,
                    w.asSpecialization().TemplateArgs, bindings);
        }
        default:
            return isEqual(pattern, written, [&](Name const& x, Name const& y)
            {
                return sameName(x, y);
            });
        }
    }

    /*  Return a template template argument as a type argument with the same name.

        `bindTemplate` binds a type argument, and `bind` can compare it with this
        one. Any other argument, and a pack expansion, is returned as it is.
    */
    static
    Polymorphic<TArg>
    asTypeArg(Polymorphic<TArg> const& arg)
    {
        MRDOCS_CHECK_OR(arg->isTemplate() && !arg->IsPackExpansion, arg);
        std::string_view text = arg->asTemplate().Name;
        Optional<Polymorphic<Name>> scope;
        Polymorphic<Name> name(std::in_place_type<IdentifierName>);
        for (bool more = true; more;)
        {
            std::size_t const pos = text.find("::");
            more = pos != text.npos;
            std::string_view const part = text.substr(0, pos);
            text.remove_prefix(more ? pos + 2 : text.size());
            if (part.empty())
            {
                continue;
            }
            name = Polymorphic<Name>(std::in_place_type<IdentifierName>);
            name->Identifier = std::string(part);
            name->Prefix = std::move(scope);
            scope = name;
        }
        Polymorphic<Type> type(std::in_place_type<NamedType>);
        type->asNamed().Name = std::move(name);
        Polymorphic<TArg> result(std::in_place_type<TypeTArg>);
        result->asType().Type = std::move(type);
        return result;
    }

    /*  Return whether an argument matches one argument of a specialization. */
    bool
    matchArg(
        Polymorphic<TArg> const& pattern,
        Polymorphic<TArg> const& written,
        Bindings& bindings) const
    {
        if (std::string const* name = wildcardName(*pattern))
        {
            // The `N` of `same<N, N>` stands for any argument
            return bind(*name, written, bindings);
        }
        if (pattern->isTemplate() && !pattern->IsPackExpansion &&
            wildcardNamed(pattern->asTemplate().Name))
        {
            // The second `C` of `is_alloc<C<T>, C>` stands for any template
            return bind(
                pattern->asTemplate().Name, asTypeArg(written), bindings);
        }
        if (pattern->isType())
        {
            Polymorphic<Type> const& type = pattern->asType().Type;
            if (std::string const* name = wildcardName(*type);
                name && !type->IsConst && !type->IsVolatile)
            {
                // The `T` of `box<T, T>` stands for any argument
                return bind(*name, asTypeArg(written), bindings);
            }
            if (written->isConstant())
            {
                return isSameArg(pattern, written);
            }
            MRDOCS_CHECK_OR(written->isType(), false);
            return matchType(type, written->asType().Type, bindings);
        }
        return isSameArg(pattern, written);
    }

    /*  Return whether an argument is a pack expansion, such as `Ts...`.

        An argument from a tagfile has the flag in its type.
    */
    static
    bool
    isPack(Polymorphic<TArg> const& arg)
    {
        return arg->IsPackExpansion ||
            (arg->isType() && arg->asType().Type->IsPackExpansion);
    }

    /*  Return whether each argument matches the one at the same position of a specialization.

        A pack at the end matches all the arguments that are left, also when there
        are none. An argument with a true flag in `loose` matches anything, also
        when `written` has no argument at its position.
    */
    bool
    matchArgs(
        std::vector<Polymorphic<TArg>> const& patterns,
        std::vector<Polymorphic<TArg>> const& written,
        Bindings& bindings,
        std::vector<bool> const* loose = nullptr) const
    {
        std::size_t i = 0;
        for (; i < patterns.size(); ++i)
        {
            if (isPack(patterns[i]))
            {
                return i + 1 == patterns.size() && i <= written.size();
            }
            if (loose && i < loose->size() && (*loose)[i])
            {
                // `written` can have no argument here
                continue;
            }
            MRDOCS_CHECK_OR(i < written.size(), false);
            MRDOCS_CHECK_OR(
                matchArg(patterns[i], written[i], bindings), false);
        }
        return i == written.size() || (loose && i > written.size());
    }
};

/*  Return the set of the specializations of a class template.

    @code{.cpp}
    template <class T, class U = T> struct box;
    template <class T> struct box<T*>;
    template <> struct box<char>;
    @endcode
    With these three as `siblings`, the primary template is the first one, and
    the arguments of the others are `T*, T*` and `char, char`. They have the
    default arguments, and the target of each alias, so that a comparison does
    not have to find them again.

    A partial specialization that the corpus and a tagfile both have is in the
    set once.

    @param lookup The source of the nodes.
    @param siblings The primary template and its specializations.
    @param hooks The functions that look up the names in the arguments.
*/
template <class Node>
SpecializationSet<Node>
buildSpecializationSet(
    NodeReader<Node> const& lookup,
    std::span<Node const> siblings,
    SpecializationHooks<Node> const& hooks);

/*  Return the specialization that C++ uses for some arguments, or null when it is unknown.

    @code{.cpp}
    template <class T, class U = void> struct box;
    template <class T> struct box<T*>;
    template <class T> struct box<T const*>;
    template <> struct box<char>;
    template <class T> requires (sizeof(T) > 8) struct box<T>;
    @endcode

    | Arguments          | Result                                          |
    |--------------------|-------------------------------------------------|
    | `char, void`       | `box<char>`, the explicit specialization        |
    | `int const*, void` | `box<T const*>`, more specialized than `box<T*>` |
    | `int, int`         | the primary template, since nothing else matches |
    | `int, void`        | null, since MrDocs does not check the constraint |

    A specialization with an argument that `NonDeducedArgs` finds is unknown
    in the same way as the one with a constraint.

    A tagfile can leave out the default argument `void`. When no parameter of
    the primary template has one, the arguments that both lists have are
    compared, and the result is the only specialization that matches them.

    @param lookup The source of the nodes.
    @param scope The scope of the template.
    @param set The specializations.
    @param arguments The arguments, with the default ones, and with the target
    of each alias.
    @param found Any node of the set. It is the result when nothing matches and
    the set has no primary template, unless it is a specialization.
    @param fallBackToPrimary Whether the result is the primary template, and not
    null, when the specialization is unknown.
*/
template <class Node>
Node
pickFromSet(
    NodeReader<Node> const& lookup,
    Node scope,
    SpecializationSet<Node> const& set,
    std::vector<Polymorphic<TArg>> const& arguments,
    Node found,
    bool fallBackToPrimary);

/*  Return the specialization of a class template that a component of a reference names.

    @code{.cpp}
    template <class T> struct box;
    template <class T> struct box<T*>;
    template <> struct box<char>;
    void box_size(int);
    @endcode
    With these candidates, the component `box<int*>` gives `box<T*>`. The other
    names, and a `box<int>` that is only used, are ignored.

    @param lookup The source of the nodes.
    @param scope The scope that the candidates were found in.
    @param candidates The nodes to choose from.
    @param component The component, with the template arguments.
    @param hooks The functions that look up the names in the arguments.
    @param fallBackToPrimary Whether the result is the primary template, and not
    null, when the specialization is unknown.
    @return The specialization, as `pickFromSet` returns it. When there is no
    class template or concept with the name, the only function template with it,
    or nothing.
*/
template <class Node>
std::optional<Node>
pickSpecializationAmong(
    NodeReader<Node> const& lookup,
    Node scope,
    std::span<Node const> candidates,
    ParsedRefComponent const& component,
    SpecializationHooks<Node> const& hooks,
    bool fallBackToPrimary);

} // mrdocs::detail

#endif
