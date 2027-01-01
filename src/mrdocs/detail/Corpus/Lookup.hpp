//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_LOOKUP_HPP

#include "../ParseRef/ParseRefChars.hpp"
#include "CorpusLookupOperations.hpp"
#include "Lookup/LookupSource.hpp"
#include "Lookup/LookupState.hpp"
#include "Lookup/SpecializationMatcher.hpp"
#include "Lookup/TemplateArguments.hpp"
#include "NameNode.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <mrdocs/Support/ScopeExit.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallVector.h>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs::detail {

// These functions call each other, so they are declared before the first
// one that calls them.

template <LookupSource S>
bool
isSameEntity(
    S const& source,
    Name const& a,
    Name const& b,
    typename S::Node context);

template <LookupSource S>
bool
isSameTemplateArgument(
    Polymorphic<TArg> const& lhs,
    Polymorphic<TArg> const& rhs,
    S const& source,
    typename S::Node context);

template <LookupSource S>
bool
tagfileNameCanMeanSymbol(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node context,
    Name const& written,
    Name const& symbol);

template <LookupSource S>
bool
tagfileNameCanMeanEntry(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node context,
    Name const& written,
    Name const& argument);

template <LookupSource S>
void
appendMembersNamed(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node scope,
    ParsedRefComponent const& component,
    llvm::SmallVectorImpl<typename S::Node>& out);

template <LookupSource S>
typename S::Node
resolveComponents(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node current,
    ParsedRef const& parsed,
    std::size_t start,
    bool lookUpFirst,
    bool fallBackToPrimary);

template <LookupSource S>
std::optional<typename S::Node>
pickSpecialization(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node scope,
    std::span<typename S::Node const> candidates,
    ParsedRefComponent const& component);

template <LookupSource S>
typename S::Node
attachSpecializationEntry(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node node,
    ParsedRefComponent const& component,
    bool fallBackToPrimary);

template <LookupSource S>
typename S::Node
attachSpecializationEntryFromText(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node context,
    typename S::Node node,
    std::string_view text);

template <LookupSource S>
typename S::Node
aliasTemplateTarget(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node alias,
    std::vector<Polymorphic<TArg>> const& args);

template <LookupSource S>
typename S::Node
resolveName(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node context,
    std::string_view text);

template <LookupSource S>
std::vector<Polymorphic<TArg>>
canonicalArguments(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node context,
    std::vector<Polymorphic<TArg>> args,
    std::size_t depth,
    bool qualify = true);

template <LookupSource S>
Polymorphic<Type>
canonicalType(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node context,
    Polymorphic<Type> type,
    std::size_t depth,
    bool qualify = true);

template <LookupSource S>
typename S::Node
resolveNameThroughAliasTemplate(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node context,
    std::string_view text);

/*  Return whether a name can go through a symbol of this kind with `::`.

    @code{.cpp}
    namespace lib
    {
        enum color { red };
        void draw(int);
        void draw(char);
    }
    @endcode
    The name `lib::color::red` goes through the namespace `lib` and the enum
    `color`. No name goes through the overload set `draw`, although it has
    members in the corpus. The same is true for a using-declaration.
*/
inline
bool
isScope(SymbolKind const kind) noexcept
{
    return kind == SymbolKind::Namespace ||
        kind == SymbolKind::Record ||
        kind == SymbolKind::Enum;
}

/*  Return the text of a type without the `const` and `volatile` at its two ends.

    `const lib::node volatile` gives `lib::node`. `constant` does not change,
    since the word goes on after `const`. The result points into `text`.
*/
std::string_view
removeConstVolatile(std::string_view text);

/*  Return whether two texts are the same code, with spaces in other places.

    | First text     | Second text   | Result |
    |----------------|---------------|--------|
    | `char const *` | `char const*` | true   |
    | `box< int > >` | `box<int>>`   | true   |
    | `unsigned int` | `unsignedint` | false  |

    Each tool puts other spaces in the arguments of a specialization. A space
    between two words is not optional.
*/
bool
isSameIgnoringOptionalSpaces(std::string_view a, std::string_view b) noexcept;

/*  Remove a scope from the names in the text of some template arguments.

    With the scope `lib`, the text `lib::node, lib::node*` becomes
    `node, node*`. This is the text that a declaration inside `lib` has.

    A name can also be in a scope around that one. With the scope
    `lib::detail`, the text `lib::detail::a, lib::b` becomes `a, b`.

    The scope has to be at the start of a name. With the scope `lib`, the
    text `other::lib::node` does not change.
*/
std::string
removeScopeFromNames(std::string_view arguments, std::string_view scope);

/*  Return whether a tagfile entry is the page of a symbol with the same name.

    | Symbol                | Entry       | Result |
    |-----------------------|-------------|--------|
    | `box`                 | `box`       | true   |
    | `box`                 | `box<int>`  | false  |
    | `box<T*>`             | `box`       | false  |
    | `box<int>`, only used | `box`       | true   |
    | `box<int>`, only used | `box<int>`  | true   |
    | `box<int>`, only used | `box<char>` | false  |

    A `box<int>` that is only used, as in `void f(box<int>)`, has no
    declaration of its own, so the page of `box` documents it.

    The arguments of two declared specializations, such as `box<int>` and
    `box<char>`, are not compared. The caller found the entry with the
    arguments of the symbol.
*/
bool
entryDocumentsSymbol(
    TemplateSignature const& symbolSignature,
    TemplateSignature const& entrySignature);

/*  Return a node when it is a scope, or the nearest scope around it, or null.

    @code{.cpp}
    namespace lib
    {
        void draw(int);
        void draw(char);
    }
    @endcode
    It gives `lib` for `lib` itself, for the overload set `draw`, and for each
    of the two functions.
*/
template <LookupSource S>
typename S::Node
nearestScope(S const& source, typename S::Node context)
{
    while (context)
    {
        if (isScope(source.kind(context)))
        {
            return context;
        }
        context = source.parent(context);
    }
    return {};
}

/*  Return the qualified name of a node, without template arguments.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box { T value; };
        template <> struct box<char> { char letter; };
        namespace { struct hidden; }
    }
    @endcode
    The member `letter` gives `lib::box::letter`. The class `hidden` gives
    `lib::<unnamed namespace>::hidden`, a name that no lookup finds. The
    global namespace gives an empty string.
*/
template <LookupSource S>
std::string
qualifiedName(S const& source, typename S::Node const node)
{
    using Node = typename S::Node;
    std::vector<std::string> parts;
    Node around{};
    for (Node n = node; n; n = around)
    {
        around = source.parent(n);
        std::string_view const name = source.name(n);
        if (name.empty() && !around)
        {
            // The global namespace
            break;
        }
        if (name.empty())
        {
            std::string unnamed = "<unnamed ";
            unnamed += toString(source.kind(n));
            unnamed += ">";
            parts.push_back(std::move(unnamed));
            continue;
        }
        parts.emplace_back(name);
    }
    std::string result;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it)
    {
        result += result.empty() ? "" : "::";
        result += *it;
    }
    return result;
}

/*  Return the signature of a function, parsed at most once in a lookup.

    @code{.cpp}
    struct canvas { void draw(int) const; };
    @endcode
    A tagfile lists `draw` with the text `(int) const`. The first call parses
    the text, and `state` keeps the result, because a lookup compares each
    candidate several times. A symbol of the corpus has its signature already,
    so `state` does not keep it. A node that is no function gives an empty
    signature.
*/
template <LookupSource S>
FunctionSignature
cachedFunctionSignature(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const node)
{
    if (auto const it = state.functions.find(node);
        it != state.functions.end())
    {
        return it->second;
    }
    FunctionSignature signature = source.function(node);
    if (signature.storage)
    {
        state.functions.emplace(node, signature);
    }
    return signature;
}

/*  Return the parameters and the arguments of a template, parsed at most once in a lookup.

    @code{.cpp}
    template <class T> struct box;
    template <class T> struct box<T*>;
    @endcode
    A tagfile lists the second template with the texts `box< T * >` and
    `class T`. The first call parses them, and `state` keeps the result. The
    lists in the result are valid as long as `state`. A node that is no
    template gives an empty signature.
*/
template <LookupSource S>
TemplateSignature
cachedTemplateSignature(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const node)
{
    if (auto const it = state.templates.find(node);
        it != state.templates.end())
    {
        return it->second;
    }
    TemplateSignature signature = source.templ(node);
    if (signature.storage)
    {
        state.templates.emplace(node, signature);
    }
    return signature;
}

/*  Return the entry of the class template that a name without arguments means, or null.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box { void get(); };
        template <> struct box<char> { void only(); };
    }
    @endcode
    A tagfile lists both classes under the name `box` of `lib`. The `box` of
    `lib::box::get` means the first one, so `lib::box::only` finds nothing.

    The result is null for a component with arguments, and when an entry with
    the name is no class template or concept. A tagfile lists the
    specializations after the primary template, so the first one ends the
    search.
*/
template <LookupSource S>
typename S::Node
primaryTemplateEntry(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope,
    ParsedRefComponent const& component)
{
    using Node = typename S::Node;
    if (!scope || component.Name.empty() ||
        component.HasTemplateArguments || component.isOperator() ||
        component.isConversion())
    {
        return {};
    }
    Node primary{};
    bool any = false;
    SymbolKind kind = SymbolKind::Record;
    for (Node const member: source.visibleMembers(scope, component))
    {
        if (symbolOf(member))
        {
            continue;
        }
        SymbolKind const memberKind = source.kind(member);
        TemplateSignature const templ =
            cachedTemplateSignature(source, state, member);
        bool const sameKind = any ? memberKind == kind :
            (memberKind == SymbolKind::Record ||
             memberKind == SymbolKind::Concept);
        if (!sameKind || !templ.present)
        {
            return {};
        }
        // The primary template is before its specializations, so there is
        // none when `any` is false
        if (templ.primary)
        {
            return any ? primary : Node{};
        }
        if (!primary && templ.args.empty() && !templ.implicit)
        {
            primary = member;
        }
        kind = memberKind;
        any = true;
    }
    return primary;
}

/*  Return the node of a qualified name, searched only from the global namespace, or null.

    @code{.cpp}
    namespace lib
    {
        struct widget;
        void draw(int);
    }
    @endcode
    `lib::widget`, `::lib::widget` and `lib::draw(int)` give a node, and
    `widget` gives null.
*/
template <LookupSource S>
typename S::Node
findByQualifiedName(S const& source, std::string_view const name)
{
    std::string_view const text =
        name.starts_with("::") ? name.substr(2) : name;
    auto const parsed = mrdocs::parse<ParsedRef>(text);
    if (!parsed || parsed->Components.empty())
    {
        return {};
    }
    LookupState<typename S::Node> state;
    return resolveComponents(
        source, state, source.global(), *parsed, 0, true, false);
}

/*  How much of a reference a member matches, from its name to its whole function type.

    @code{.cpp}
    struct canvas
    {
        void draw(char);
        void draw(int) const;
    };
    @endcode
    For the reference `canvas::draw(int)`, the first function has the level
    `FunctionParametersSize`, and the second one `FunctionParameters`. The
    greater level is the better match, so the reference means the second one.

    Each level includes the ones before it, except that a function needs no
    documentation comment for the levels after
    `FunctionParametersSizeAndDocumented`. The first check that fails ends the
    comparison.
*/
enum class MatchLevel {
    // Another name: the reference `operator==` and the member `operator!=`
    None,
    // The same name: `box<int>` and the function `void box()`
    Name,
    // The same number of template arguments: `box<int>` and the
    // specialization `box<char>`. A `box<int>` that is only used, as in
    // `void f(box<int>)`, also has this level, below the declarations that
    // the arguments pick
    TemplateArgsSize,
    // The same template arguments: `box<int>` and the specialization
    // `box<int>`
    TemplateArgs,
    // The same number of parameters: `draw(int)` and `void draw(char)`
    FunctionParametersSize,
    // The same number of parameters, and the function has a documentation
    // comment. It is preferred when no function has the same types
    FunctionParametersSizeAndDocumented,
    // The same parameter types: `draw(int)` and `void draw(int) const`
    FunctionParameters,
    // The same `const`, `volatile`, `&` and `&&`: `draw(int) const` and
    // `void draw(int) const noexcept`
    Qualifiers,
    // Both have a `noexcept`, or neither does: `draw(int) noexcept` and
    // `void draw(int) noexcept(false)`
    NoExceptDefinition,
    // The same kind of `noexcept`, which is true, false or an expression:
    // `draw(int) noexcept(N > 0)` and `void draw(int) noexcept(N > 1)`
    NoExceptKind,
    // The same `noexcept`: `draw(int) noexcept(N > 0)` and
    // `void draw(int) noexcept(N > 0)`
    NoExceptOperand
};

/*  The result of `followAlias`. The comment of that function has an example of each value. */
enum class AliasResult {
    // The node stays. It is no alias, or it is a using-declaration of a
    // function or an enumerator, which have no members
    NotAlias,
    // The node is now the target of the alias
    Followed,
    // The node is an alias of something that has no node, such as `int`
    Unresolved
};

/*  Replace an alias by its target.

    @code{.cpp}
    namespace lib
    {
        struct widget;
        void draw();
    }
    namespace shapes = lib;
    using item = lib::widget;
    using part = item;
    using index = int;
    using lib::draw;
    @endcode
    | Node     | Node after the call | Result       |
    |----------|---------------------|--------------|
    | `shapes` | `lib`               | `Followed`   |
    | `item`   | `lib::widget`       | `Followed`   |
    | `part`   | `item`              | `Followed`   |
    | `index`  | `index`             | `Unresolved` |
    | `draw`   | `draw`              | `NotAlias`   |

    One call follows one alias, so the caller repeats it for `part`.
*/
template <LookupSource S>
AliasResult
followAlias(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node& node)
{
    using Node = typename S::Node;
    SymbolKind const kind = source.kind(node);
    if (kind != SymbolKind::Typedef &&
        kind != SymbolKind::NamespaceAlias &&
        kind != SymbolKind::Using)
    {
        return AliasResult::NotAlias;
    }
    Node const next = cachedAliasTarget(source, state, node);
    if (!next)
    {
        // In `using lib::draw;`, the function `draw` has no members
        return kind == SymbolKind::Using ?
            AliasResult::NotAlias : AliasResult::Unresolved;
    }
    node = next;
    return AliasResult::Followed;
}

/*  Return whether two parameter types declare the same function.

    @code{.cpp}
    namespace lib { struct widget; }
    @endcode
    With `lib` as the context:

    | First type   | Second type   | Result |
    |--------------|---------------|--------|
    | `widget`     | `lib::widget` | true   |
    | `int const`  | `int`         | true   |
    | `int[3]`     | `int*`        | true   |
    | `int const*` | `int*`        | false  |
*/
template <LookupSource S>
bool
isSameParameterType(
    Polymorphic<Type> const& lhs,
    Polymorphic<Type> const& rhs,
    S const& source,
    typename S::Node const context)
{
    return isDecayedEqual(lhs, rhs, [&](Name const& a, Name const& b)
    {
        return isSameEntity(source, a, b, context);
    });
}

/*  Return whether two template arguments are the same, with their names read from a context.

    @code{.cpp}
    namespace lib { struct node; }
    @endcode
    With `lib` as the context, `node` and `lib::node` are the same. `node` and
    `node const` are not.
*/
template <LookupSource S>
bool
isSameTemplateArgument(
    Polymorphic<TArg> const& lhs,
    Polymorphic<TArg> const& rhs,
    S const& source,
    typename S::Node const context)
{
    return isEqual(lhs, rhs, [&](Name const& a, Name const& b)
    {
        return isSameEntity(source, a, b, context);
    });
}

/*  Return the level of a member that matches all that a component of a reference writes.

    For the reference `box<int>::draw(int)`, it is `TemplateArgs` for
    `box<int>`, and `Qualifiers` for `draw`, whose `checkParameters` is true.
    The levels after `Qualifiers` compare the `noexcept`, which a reference
    seldom writes.
*/
inline
MatchLevel
fullMatchLevel(ParsedRef const* const ref, bool const checkParameters) noexcept
{
    return !checkParameters || !ref->HasFunctionParameters
        ? MatchLevel::TemplateArgs
        : MatchLevel::Qualifiers;
}

/*  Return the candidate that matches a component of a reference best, with its level.

    @code{.cpp}
    struct canvas
    {
        void draw(int);
        void draw(char) const;
    };
    @endcode
    For the component `draw` of the reference `canvas::draw(char)`, both
    functions are candidates. The first one has the level
    `FunctionParametersSize`, and the second one `FunctionParameters`, so the
    second one is the result, although the reference does not write `const`.

    `MatchLevel` lists what is compared, in order. The first of two candidates
    with the same level wins. For a component with template arguments that no
    candidate has, `pickSpecialization` picks the result.

    @param source The source of the candidates.
    @param state The state of the lookup.
    @param context The scope the candidates are members of.
    @param candidates The members with the name of the component.
    @param component The component.
    @param ref The whole reference, or null when `checkParameters` is false.
    @param checkParameters Whether to compare the function parameters of
    `ref`, which belong to its last component.
    @return The best match with its level, or null with `MatchLevel::None`.
*/
template <LookupSource S>
std::pair<typename S::Node, MatchLevel>
bestMatch(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::span<typename S::Node const> const candidates,
    ParsedRefComponent const& component,
    ParsedRef const* ref,
    bool const checkParameters)
{
    using Node = typename S::Node;
    MRDOCS_ASSERT(ref != nullptr || !checkParameters);
    auto const highestMatchLevel = fullMatchLevel(ref, checkParameters);
    auto matchLevel = MatchLevel::None;
    Node res{};
    for (Node const member : candidates)
    {
        MatchLevel const memberMatchLevel = [&]() -> MatchLevel
        {
            auto matchRes = MatchLevel::None;
            FunctionSignature const F =
                cachedFunctionSignature(source, state, member);

            // The caller compared the names. The operator of an `operator==`
            // and the type of an `operator bool` are compared here
            if (F.overloadable)
            {
                if (component.isOperator())
                {
                    MRDOCS_CHECK_OR(
                        F.overloadedOperator == component.Operator,
                        matchRes);
                }
                else if (component.isConversion())
                {
                    MRDOCS_CHECK_OR(
                        F.funcClass == FunctionClass::Conversion,
                        matchRes);
                    MRDOCS_CHECK_OR(
                        component.ConversionType == *F.returnType,
                        matchRes);
                }
            }
            matchRes = MatchLevel::Name;

            // The number of template arguments
            TemplateSignature const T =
                cachedTemplateSignature(source, state, member);
            // A `box<int>` that is only used, as in `void f(box<int>)`, is a
            // candidate too. It is the result only when no declaration is
            if (T.implicit)
            {
                bool const same = std::ranges::equal(
                    T.args, component.TemplateArguments,
                    [&](Polymorphic<TArg> const& a, Polymorphic<TArg> const& b)
                    {
                        return isSameTemplateArgument(a, b, source, context);
                    });
                return same ? MatchLevel::TemplateArgsSize : matchRes;
            }
            if (!T.present)
            {
                MRDOCS_CHECK_OR(!component.HasTemplateArguments, matchRes);
            }
            else
            {
                MRDOCS_CHECK_OR(
                    T.args.size() == component.TemplateArguments.size(),
                    matchRes);

                // For a class, `box` is the primary template, and `box<>` is a
                // specialization with an empty list. For a function template,
                // `get` and `get<>` are the same
                if (!F.isFunction)
                {
                    if (T.args.empty())
                    {
                        MRDOCS_CHECK_OR(
                            component.HasTemplateArguments == T.primary,
                            matchRes);
                    }
                }
            }
            matchRes = MatchLevel::TemplateArgsSize;

            if (T.present)
            {
                for (std::size_t i = 0; i < T.args.size(); ++i)
                {
                    auto& lhsType = T.args[i];
                    auto& rhsType  = component.TemplateArguments[i];
                    MRDOCS_CHECK_OR(
                        isSameTemplateArgument(
                            lhsType, rhsType, source, context),
                        matchRes);
                }
            }
            matchRes = MatchLevel::TemplateArgs;

            // The number of function parameters
            MRDOCS_CHECK_OR(
                checkParameters && ref->HasFunctionParameters,
                matchRes);
            MRDOCS_CHECK_OR(F.isFunction, matchRes);
            MRDOCS_CHECK_OR(
                F.paramCount() == ref->FunctionParameters.size(),
                matchRes);
            matchRes = MatchLevel::FunctionParametersSize;

            // A documentation comment. This is an intermediary level because
            // among choices that do not exactly match the function
            // parameters, we prefer the one that is documented as the most
            // "natural" choice.
            if (F.documented)
            {
                matchRes = MatchLevel::FunctionParametersSizeAndDocumented;
            }

            // The types of the function parameters
            MRDOCS_CHECK_OR(
                F.explicitObject == ref->IsExplicitObjectMemberFunction,
                matchRes);
            for (std::size_t i = 0; i < F.paramCount(); ++i)
            {
                Polymorphic<Type> const& lhsType = F.paramType(i);
                MRDOCS_ASSERT(!lhsType.valueless_after_move());
                auto& rhsType  = ref->FunctionParameters[i];
                MRDOCS_CHECK_OR(
                    isSameParameterType(lhsType, rhsType, source, context),
                    matchRes);
            }
            MRDOCS_CHECK_OR(F.variadic == ref->IsVariadic, matchRes);
            matchRes = MatchLevel::FunctionParameters;

            // The qualifiers
            MRDOCS_CHECK_OR(F.refQualifier == ref->Kind, matchRes);
            MRDOCS_CHECK_OR(F.isConst == ref->IsConst, matchRes);
            MRDOCS_CHECK_OR(F.isVolatile == ref->IsVolatile, matchRes);
            matchRes = MatchLevel::Qualifiers;

            // The `noexcept`
            MRDOCS_CHECK_OR(
                F.noexceptInfo->Implicit == ref->ExceptionSpec.Implicit,
                matchRes);
            matchRes = MatchLevel::NoExceptDefinition;
            MRDOCS_CHECK_OR(
                F.noexceptInfo->Kind == ref->ExceptionSpec.Kind,
                matchRes);
            matchRes = MatchLevel::NoExceptKind;
            MRDOCS_CHECK_OR(
                F.noexceptInfo->Operand == ref->ExceptionSpec.Operand,
                matchRes);
            matchRes = MatchLevel::NoExceptOperand;
            return matchRes;
        }();
        if (memberMatchLevel > matchLevel)
        {
            res = member;
            matchLevel = memberMatchLevel;
            // Early exit if the match level is the highest possible
            // for the component and the parsed reference
            if (matchLevel >= highestMatchLevel)
            {
                break;
            }
        }
    }

    // No candidate has the template arguments. For `box<int*>`, the
    // specialization `box<T*>` can still match, or the primary template. A
    // `box<char>` only has the same number of arguments, and is no match
    if (component.HasTemplateArguments &&
        matchLevel < MatchLevel::TemplateArgs)
    {
        if (auto const picked = pickSpecialization(
                source, state, context, candidates, component))
        {
            res = *picked;
            matchLevel = !res ?
                MatchLevel::None : MatchLevel::TemplateArgs;
        }
    }

    return {res, matchLevel};
}

/*  Remove the candidates that a name with template arguments cannot mean.

    @code{.cpp}
    namespace lib
    {
        template <class T> void get(T);
        void get(int);
    }
    @endcode
    The reference `lib::get<int>` cannot mean the second function. When no
    function template is left, the overload set of the name is removed too.

    The entries of a tagfile stay, since it does not say which functions are
    templates.
*/
template <LookupSource S>
void
eraseNonTemplateFunctions(
    S const& source,
    LookupState<typename S::Node>& state,
    llvm::SmallVectorImpl<typename S::Node>& candidates)
{
    using Node = typename S::Node;
    bool hasTemplate = false;
    llvm::erase_if(candidates, [&](Node const node)
    {
        MRDOCS_CHECK_OR(
            symbolOf(node) && source.kind(node) == SymbolKind::Function,
            false);
        bool const isTemplate =
            cachedTemplateSignature(source, state, node).present;
        hasTemplate |= isTemplate;
        return !isTemplate;
    });
    if (!hasTemplate)
    {
        llvm::erase_if(candidates, [&](Node const node)
        {
            return source.kind(node) == SymbolKind::Overloads;
        });
    }
}

/*  Find the member of a scope that a component of a reference names, with its level.

    @code{.cpp}
    // The library, in a tagfile
    namespace lib
    {
        struct b;
        void swap(b&, b&);
    }

    // The project
    namespace lib
    {
        struct a;
        void swap(a&, a&);
    }
    @endcode
    For the `swap` of the reference `lib::swap(b&, b&)`, the symbol of the
    project has the level `FunctionParametersSize`, and the entry of the
    tagfile has `FunctionParameters`. The greater level wins, so the result is
    the entry.

    The symbol wins when the levels are equal. When the symbol has a page, it
    also wins if its parameter types match and only the qualifiers of the
    entry match better.

    @param source The source of the scope.
    @param state The state of the lookup.
    @param scope The scope, or an alias of it, which is followed first.
    @param component The component.
    @param ref The whole reference, or null when `checkParameters` is false.
    @param checkParameters Whether to compare the function parameters of
    `ref`, which belong to its last component.
    @return The best match with its level, or null with `MatchLevel::None`.
*/
template <LookupSource S>
std::pair<typename S::Node, MatchLevel>
findMemberWithLevel(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope,
    ParsedRefComponent const& component,
    ParsedRef const* ref,
    bool const checkParameters)
{
    using Node = typename S::Node;
    std::pair<Node, MatchLevel> const none{Node{}, MatchLevel::None};
    Node context = scope;
    MRDOCS_CHECK_OR(context, none);

    // If the scope is an alias, look in its target, which can be another
    // alias. The limit is greater than the length of the chains in real code
    constexpr int maxAliasSteps = 8;
    for (int step = 0; step < maxAliasSteps; ++step)
    {
        AliasResult const result = followAlias(source, state, context);
        MRDOCS_CHECK_OR(result != AliasResult::Unresolved, none);
        if (result == AliasResult::NotAlias)
        {
            break;
        }
    }
    MRDOCS_CHECK_OR(source.kind(context) != SymbolKind::Typedef &&
                    source.kind(context) != SymbolKind::NamespaceAlias,
                    none);

    llvm::SmallVector<Node, 8> candidates;
    appendMembersNamed(source, state, context, component, candidates);
    if (component.HasTemplateArguments)
    {
        eraseNonTemplateFunctions(source, state, candidates);
    }
    auto const firstEntry = std::ranges::stable_partition(
        candidates, [](Node const& member)
        {
            return symbolOf(member) != nullptr;
        }).begin();
    std::span<Node const> const symbols(candidates.begin(), firstEntry);
    std::span<Node const> const entries(firstEntry, candidates.end());

    auto best = bestMatch(
        source, state, context, symbols, component, ref, checkParameters);
    // Whether the tagfiles cannot have a better match than the symbol. A
    // using-declaration has no arguments to compare, and a `box<int>` that is
    // only used is found by its own arguments
    bool const settled = best.first &&
        (best.second >= fullMatchLevel(ref, checkParameters) ||
         source.kind(best.first) == SymbolKind::Using ||
         (best.second == MatchLevel::TemplateArgsSize &&
          cachedTemplateSignature(source, state, best.first).implicit));
    if (!settled && !entries.empty())
    {
        ParsedRefComponent named = component;
        named.HasTemplateArguments = false;
        named.TemplateArguments.clear();
        auto const bestEntry = bestMatch(
            source, state, context, entries, named, ref, checkParameters);
        // A tagfile does not have the arguments of a function, as the `int`
        // of `get<int>(char)`. The symbols are compared again without them,
        // so that the two levels can be compared
        if (component.HasTemplateArguments && bestEntry.first &&
            source.kind(bestEntry.first) == SymbolKind::Function)
        {
            auto const overload = bestMatch(
                source, state, context, symbols, named, ref, checkParameters);
            best = overload.second > best.second ? overload : best;
        }
        // With the same parameter types, only the qualifiers differ. The page
        // of the project is then better than the page of the library
        Symbol const* const symbol = symbolOf(best.first);
        bool const keepSymbol =
            symbol &&
            mightGenerate(*symbol) &&
            best.second >= MatchLevel::FunctionParameters;
        if (bestEntry.second > best.second && !keepSymbol)
        {
            return bestEntry;
        }
    }
    if (best.first)
    {
        // A link to `box<int>` can go to the page of `box`. The base class of a
        // declaration cannot be replaced like this, so it is not permissive
        best.first = attachSpecializationEntry(
            source, state, best.first, component,
            checkParameters && state.permissive);
    }
    return best;
}

/*  Find the member of a scope that a component of a reference names, or null.

    It is the member that `findMemberWithLevel` finds, without the level.
*/
template <LookupSource S>
typename S::Node
findMember(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    ParsedRefComponent const& component,
    ParsedRef const* ref,
    bool const checkParameters)
{
    return findMemberWithLevel(
        source, state, context, component, ref, checkParameters).first;
}

/*  Return whether two written names mean the same entity, when read from a context.

    @code{.cpp}
    namespace lib
    {
        namespace detail
        {
            template <class T> struct box { struct item; };
        }
    }
    namespace other { template <class T> struct box; }
    @endcode
    With `lib::detail` as the context:

    | First name       | Second name        | Result |
    |------------------|--------------------|--------|
    | `box`            | `lib::detail::box` | true   |
    | `detail::box`    | `lib::detail::box` | true   |
    | `other::box`     | `lib::detail::box` | false  |
    | `box<int>::item` | `box<char>::item`  | false  |
    | `box<int>`       | `box<char>`        | true   |

    The components are compared from the last one. The scopes that only one
    name writes must be the ones around the context. The last row is true
    because the caller compares the arguments of the last component.

    Two names without template arguments are compared by ID when both have the
    ID of a symbol.
*/
template <LookupSource S>
bool
isSameEntity(
    S const& source,
    Name const& a,
    Name const& b,
    typename S::Node const context)
{
    using Node = typename S::Node;
    if (a.id != SymbolID::invalid && b.id != SymbolID::invalid &&
        !a.isSpecialization() && !b.isSpecialization())
    {
        return a.id == b.id;
    }
    Name const* lhs = &a;
    Name const* rhs = &b;
    while (lhs && rhs)
    {
        if (lhs->Identifier != rhs->Identifier)
        {
            return false;
        }
        // The caller compares the arguments of the last component, and those of
        // a scope are compared here
        if (lhs != &a && lhs->isSpecialization() && rhs->isSpecialization() &&
            !std::ranges::equal(
                lhs->asSpecialization().TemplateArgs,
                rhs->asSpecialization().TemplateArgs,
                [&](Polymorphic<TArg> const& x, Polymorphic<TArg> const& y)
                {
                    return isSameTemplateArgument(x, y, source, context);
                }))
        {
            return false;
        }
        lhs = lhs->Prefix ? &**lhs->Prefix : nullptr;
        rhs = rhs->Prefix ? &**rhs->Prefix : nullptr;
    }
    if (!lhs && !rhs)
    {
        return true;
    }
    // One name has more scopes, such as `lib::detail` when the names are
    // `box` and `lib::detail::box`. They must be around the context
    Name const* const rest = lhs ? lhs : rhs;
    Node start = context;
    Name const* name = rest;
    Node scope = start;
    while (name && scope)
    {
        if (name->Identifier != source.name(scope))
        {
            name = rest;
            start = source.parent(start) ? source.parent(scope) : Node{};
            if (!start)
            {
                return false;
            }
            scope = start;
            continue;
        }
        name = name->Prefix ? &**name->Prefix : nullptr;
        scope = source.parent(scope);
    }
    return !name;
}

/*  Give the matcher of specializations the data of a lookup source.

    `Lookup/SpecializationMatcher.cpp` is compiled once per node type, and not
    once per source. It reads a source through the virtual functions of
    `NodeReader`, which this class implements.

    @tparam S The source to read.
*/
template <LookupSource S>
class SourceReader final
    : public NodeReader<typename S::Node>
{
    // It must outlive the reader
    S const& source_;

    // It keeps the signatures that `templ` and `function` parse, and must
    // outlive the reader
    LookupState<typename S::Node>& state_;

public:
    using Node = typename S::Node;

    /*  Construct the reader of a source, for the lookup that has the state. */
    SourceReader(
        S const& source,
        LookupState<typename S::Node>& state) noexcept
        : source_(source)
        , state_(state)
    {
    }

    /*  Return the kind of a node. */
    SymbolKind
    kind(Node node) const override
    {
        return source_.kind(node);
    }

    /*  Return the name of a node, without its scopes. */
    std::string_view
    name(Node node) const override
    {
        return source_.name(node);
    }

    /*  Return the scope of a node. */
    Node
    parent(Node node) const override
    {
        return source_.parent(node);
    }

    /*  Return the template signature of a node. */
    TemplateSignature
    templ(Node node) const override
    {
        return cachedTemplateSignature(source_, state_, node);
    }

    /*  Return the function signature of a node. */
    FunctionSignature
    function(Node node) const override
    {
        return cachedFunctionSignature(source_, state_, node);
    }

    /*  Return whether two names mean the same entity, when read from a context.

        @code{.cpp}
        // The library
        namespace lib
        {
            struct node;
            template <class T> struct box;
            template <> struct box<node>;
        }

        // The project
        struct node;
        @endcode
        A tagfile lists the specialization as `box< node >`, so `a` is `node`
        and the context is `lib`. The result is false when `b` is the class of
        the project, although the two names have the same text.
    */
    bool
    isSameEntity(
        Name const& a, Name const& b, Node context) const override
    {
        MRDOCS_CHECK_OR(detail::isSameEntity(source_, a, b, context), false);
        bool const isFromTagfile = context && !symbolOf(context) &&
            a.id == SymbolID::invalid;
        MRDOCS_CHECK_OR(isFromTagfile, true);
        return b.id != SymbolID::invalid
            ? tagfileNameCanMeanSymbol(source_, state_, context, a, b)
            : tagfileNameCanMeanEntry(source_, state_, context, a, b);
    }
};

/*  Look up a reference from one scope, one component after the other, or return null.

    @code{.cpp}
    namespace lib
    {
        struct widget { void draw(); };
    }
    @endcode
    From `lib`, the reference `widget::draw` finds `widget` in `lib`, and then
    `draw` in `widget`. From the global namespace it finds nothing.

    When a component is found only in a tagfile, `resolveComponents` looks up the
    rest in the tagfiles.
*/
template <LookupSource S>
typename S::Node
lookupReferenceInScope(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node scope,
    ParsedRef const& ref)
{
    using Node = typename S::Node;
    for (std::size_t i = 0; i < ref.Components.size(); ++i)
    {
        ParsedRefComponent const& component = ref.Components[i];
        bool const isLast = i == ref.Components.size() - 1;
        Node found = findMember(
            source, state, scope, component, &ref, isLast);
        if (found && !symbolOf(found))
        {
            return resolveComponents(
                source, state, found, ref, i, false, state.permissive);
        }
        // For `using lib::box;`, the component `box<int>` continues in the
        // specialization `lib::box<int>`
        if (!isLast && component.HasTemplateArguments && found &&
            source.kind(found) == SymbolKind::Using)
        {
            if (Node const target = cachedAliasTarget(source, state, found))
            {
                found = attachSpecializationEntry(
                    source, state, target, component, false);
            }
        }
        // For `template <class T> using wrap = box<T>;`, the component
        // `wrap<int>` continues in `box<int>`
        if (!isLast && component.HasTemplateArguments && found &&
            source.kind(found) == SymbolKind::Typedef)
        {
            if (Node const target = aliasTemplateTarget(
                    source, state, found, component.TemplateArguments))
            {
                found = target;
            }
        }
        if (!found)
        {
            return {};
        }
        scope = found;
    }
    return scope;
}

/*  Look up a reference from a scope and then from each scope around it, or return null.

    @code{.cpp}
    namespace lib
    {
        struct widget { void draw(); };
        namespace detail { struct helper; }
    }
    @endcode
    From `lib::detail`, the reference `widget::draw` is not found as
    `lib::detail::widget::draw`, and then it is found as `lib::widget::draw`.
*/
template <LookupSource S>
typename S::Node
lookupReferenceFromContext(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    ParsedRef const& ref)
{
    using Node = typename S::Node;
    for (Node scope = context; scope; scope = source.parent(scope))
    {
        if (Node const found =
                lookupReferenceInScope(source, state, scope, ref))
        {
            return found;
        }
    }
    return {};
}

/*  Return the text of a name without template arguments, or nothing when one of its scopes has them.

    `lib::box<int>` gives `lib::box`. `lib::box<int>::item` gives nothing,
    since `box<int>` can be a specialization with another `item` than the one
    of `lib::box`.
*/
inline
Optional<std::string>
qualifiedNameWithoutArguments(Name const& name)
{
    std::vector<std::string_view> parts;
    for (Name const* n = &name; n; n = n->Prefix ? &**n->Prefix : nullptr)
    {
        MRDOCS_CHECK_OR(n == &name || !n->isSpecialization(), std::nullopt);
        parts.push_back(n->Identifier);
    }
    return joinOutermostFirst(parts);
}

/*  Return the type that a name means in a scope or in the scopes around it, or null.

    @code{.cpp}
    struct node;
    namespace lib
    {
        struct widget;
        namespace detail { struct helper; }
    }
    @endcode
    From `lib::detail`, `widget` gives `lib::widget`. `node` gives null,
    because the global namespace is not searched.
*/
template <LookupSource S>
typename S::Node
nearestNonGlobalType(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string_view const text)
{
    using Node = typename S::Node;
    for (Node scope = context; source.parent(scope);
         scope = source.parent(scope))
    {
        Node nearest = resolveName(
            source, state, source.global(),
            qualifiedName(source, scope) + "::" + std::string(text));
        if (nearest && source.kind(nearest) == SymbolKind::Using)
        {
            nearest = cachedAliasTarget(source, state, nearest);
        }
        SymbolKind const kind = source.kind(nearest);
        if (nearest && (kind == SymbolKind::Record ||
            kind == SymbolKind::Enum || kind == SymbolKind::Typedef))
        {
            return nearest;
        }
    }
    return {};
}

/*  Return whether a name in a tagfile can mean a symbol of the corpus with the same text.

    @code{.cpp}
    // The library
    namespace lib
    {
        struct node;
        template <class T> struct box;
        template <> struct box<node>;
    }

    // The project
    struct node;
    @endcode
    The tagfile lists the specialization as `box< node >`, and does not say
    which `node` it is. Read from `lib`, the name is `lib::node`, so the result
    is false for the `node` of the project.

    Without `lib::node`, only the global namespace could have the name. The
    library may still have a `node` that its tagfile does not list, so the
    result is false for a class that the project documents. It is true when a
    tagfile lists a global `node` too, and when the symbol is a class of a
    dependency, such as a system header.

    A name with a scope, as `lib::node`, can also mean the symbol that a lookup
    from the global namespace finds.

    @param context The entry of the scope that writes the name.
    @param written The name in the tagfile.
    @param symbol The name of the symbol, with its ID.
*/
template <LookupSource S>
bool
tagfileNameCanMeanSymbol(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    Name const& written,
    Name const& symbol)
{
    using Node = typename S::Node;
    Optional<std::string> const text = qualifiedNameWithoutArguments(written);
    MRDOCS_CHECK_OR(text, true);
    if (Node const nearest =
            nearestNonGlobalType(source, state, context, *text))
    {
        Symbol const* const found = symbolOf(nearest);
        return found && found->id == symbol.id;
    }
    Symbol const* const global =
        symbolOf(resolveName(source, state, source.global(), *text));
    MRDOCS_CHECK_OR(
        global &&
        mightGenerate(*global),
        true);
    return (written.Prefix && global->id == symbol.id) ||
        resolveName(source, state, context, "::" + *text);
}

/*  Return whether a name in a tagfile can mean another name that has no symbol in the corpus.

    @code{.cpp}
    namespace lib
    {
        struct node;
        namespace sub
        {
            struct node;
            template <class T> struct box;
            template <> struct box<node>;
        }
    }
    @endcode
    The tagfile lists the specialization as `box< node >`. Read from
    `lib::sub`, the name is `lib::sub::node`, so the result is false for the
    argument `lib::node`. It is true when no tagfile lists the argument, or
    when the context has no type with the name.

    @param context The entry of the scope that writes the name.
    @param written The name in the tagfile.
    @param argument The other name, from the argument of a reference.
*/
template <LookupSource S>
bool
tagfileNameCanMeanEntry(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    Name const& written,
    Name const& argument)
{
    using Node = typename S::Node;
    MRDOCS_CHECK_OR(argument.Prefix, true);
    Optional<std::string> const text = qualifiedNameWithoutArguments(written);
    Optional<std::string> const other = qualifiedNameWithoutArguments(argument);
    MRDOCS_CHECK_OR(text && other, true);
    Node named = resolveName(source, state, source.global(), *other);
    if (named && source.kind(named) == SymbolKind::Using)
    {
        named = cachedAliasTarget(source, state, named);
    }
    MRDOCS_CHECK_OR(named, true);
    Node const nearest = nearestNonGlobalType(source, state, context, *text);
    return !nearest || nearest == named;
}

/*  Return a node without its symbol or its entry, when the two are different declarations.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box { void get(); };
        template <> struct box<char> { void only(); };
    }
    @endcode
    The corpus of a project that uses the library can have a symbol for
    `lib::box` and none for `lib::box<char>`, which a tagfile lists. The node of
    `lib::box<char>` then has the symbol of the first and the entry of the
    second. The result has only the entry, so that `lib::box<char>::get` finds
    nothing.

    When the symbol is a specialization that the project declares, the result
    has only the symbol.
*/
template <LookupSource S>
typename S::Node
dropMismatchedSymbolOrEntry(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const node)
{
    using Node = typename S::Node;
    if constexpr (std::same_as<Node, NameNode>)
    {
        MRDOCS_CHECK_OR(node.symbol() && node.entry(), node);
        NameNode const symbol(node.symbol());
        NameNode const entry(node.entry());
        TemplateSignature const ofSymbol =
            cachedTemplateSignature(source, state, symbol);
        TemplateSignature const ofEntry =
            cachedTemplateSignature(source, state, entry);
        MRDOCS_CHECK_OR(!entryDocumentsSymbol(ofSymbol, ofEntry), node);
        return ofSymbol.primary && !ofSymbol.implicit ? symbol : entry;
    }
    else
    {
        return node;
    }
}

/*  Append the members of a scope that a component names, inherited ones included.

    @code{.cpp}
    struct shape
    {
        void draw();
        void move();
    };
    struct circle : shape
    {
        void draw(int);
    };
    struct square : shape
    {
        using shape::draw;
        void draw(int);
    };
    @endcode
    | Scope    | Name   | Members appended                               |
    |----------|--------|------------------------------------------------|
    | `circle` | `move` | `shape::move`                                  |
    | `circle` | `draw` | `circle::draw`, which hides `shape::draw`      |
    | `square` | `draw` | `square::draw`, the using-declaration and      |
    |          |        | `shape::draw`                                  |

    The members of an inline namespace and of an unscoped enum are also
    members of the scope around it. The symbols of the corpus come before the
    entries of the tagfiles.
*/
template <LookupSource S>
void
appendMembersNamed(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const node,
    ParsedRefComponent const& component,
    llvm::SmallVectorImpl<typename S::Node>& out)
{
    using Node = typename S::Node;
    Node const scope = dropMismatchedSymbolOrEntry(source, state, node);
    llvm::SmallVector<Node, 8> found;
    bool inEntries = false;
    for (Node const member: source.visibleMembers(scope, component))
    {
        if (!inEntries && !symbolOf(member))
        {
            inEntries = true;
            if (Node const primary = primaryTemplateEntry(
                    source, state, scope, component))
            {
                found.push_back(primary);
                break;
            }
        }
        found.push_back(member);
    }
    if (source.kind(scope) == SymbolKind::Record)
    {
        bool declared = false;
        bool introduced = false;
        for (Node const member: found)
        {
            // A class of the corpus has a symbol for each of its members.
            // An entry without one hides nothing
            bool const hides = symbolOf(member) || !symbolOf(scope);
            introduced |= source.kind(member) == SymbolKind::Using;
            declared |= hides && source.kind(member) != SymbolKind::Using;
        }
        if (!declared || introduced)
        {
            llvm::SmallVector<Node, 4> visited{scope};
            appendInheritedMembersNamed(
                source, state, scope, component, found, visited);
        }
    }
    out.append(found.begin(), found.end());
}

/*  Call a function as if no other name were being looked up, and return its result.

    @code{.cpp}
    namespace lib
    {
        struct base { void draw(); };
    }
    struct shape : lib::base {};
    using item = shape;
    @endcode
    The lookup of `item::draw` follows the alias `item` to `shape`, and then
    has to look up the name `lib::base`. This function hides the aliases that
    are being followed, and the other data about the first name, during the
    second lookup. Without it, the bases of `shape`, which `state` keeps, would
    depend on the name that led to them.
*/
template <class Node, class Call>
auto
callWithFreshNameState(LookupState<Node>& state, Call const& call)
{
    std::set<Node> around;
    around.swap(state.followingAliases);
    ScopeExit const restore([&]
    {
        state.followingAliases.swap(around);
    });
    ScopeExitRestore const depth(state.expansionDepth, std::size_t(0));
    ScopeExitRestore const params(
        state.patternParams, std::span<Polymorphic<TParam> const>());
    ScopeExitRestore const strict(state.permissive, false);
    return call();
}

/*  Return the answer that a map has for a key, or compute it and keep it.

    A tagfile can list two classes that need each other. The base of `a` is
    `b::inner`, and the base of `b` is `a::inner`:

    1. To find the bases of `a`, `find` looks up `b::inner`.
    2. `b` has no such member, so the bases of `b` are searched, and `find`
       looks up `a::inner`.
    3. `a` has no such member either, so the bases of `a` are needed again.
       The map has an answer for `a`, still empty, and the lookup ends.

    The answer for `b` came from the unfinished answer for `a`. It is
    provisional, and it is removed when the answer for `a` is ready.

    @param state The state of the lookup.
    @param answers The map, which is a member of `state`.
    @param key The key, such as the class `a`.
    @param find A function that takes the empty answer and fills it.
*/
template <class Node, class Key, class Value, class Find>
Value const&
computeOnce(
    LookupState<Node>& state,
    std::map<Key, LookupAnswer<Value>>& answers,
    Key const& key,
    Find const& find)
{
    auto const [it, inserted] = answers.try_emplace(key);
    LookupAnswer<Value>& answer = it->second;
    if (!inserted)
    {
        state.readUnfinished = state.readUnfinished || answer.provisional;
        return answer.value;
    }
    bool const isFirst = !state.answering;
    bool const around = std::exchange(state.readUnfinished, false);
    {
        ScopeExitRestore const open(state.answering, true);
        callWithFreshNameState(state, [&]
        {
            find(answer.value);
        });
    }
    answer.provisional = state.readUnfinished && !isFirst;
    state.readUnfinished = around || answer.provisional;
    if (isFirst)
    {
        auto const isProvisional = [](auto const& kept)
        {
            return kept.second.provisional;
        };
        std::erase_if(state.bases, isProvisional);
        std::erase_if(state.aliasTargets, isProvisional);
        std::erase_if(state.specializations, isProvisional);
    }
    return answer.value;
}

/*  Return the node of a name that a declaration writes, such as a base class, or null.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <> struct box<int>;
        template <class T> using wrap = box<T>;
        struct widget : wrap<int> {};
    }
    @endcode
    With `lib` as the context, the base `wrap<int>` of `widget` gives the
    specialization `box<int>`, and not `wrap` or `box`.
*/
template <LookupSource S>
typename S::Node
resolveDeclaredName(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string_view const text)
{
    using Node = typename S::Node;
    if (symbolOf(context))
    {
        return resolveNameThroughAliasTemplate(source, state, context, text);
    }
    Node const found = resolveTagfileType(source, state, context, text);
    if (!found || source.kind(found) != SymbolKind::Typedef ||
        text.find('<') == std::string_view::npos)
    {
        return found;
    }
    Node const expanded =
        resolveNameThroughAliasTemplate(source, state, context, text);
    return expanded && source.kind(expanded) != SymbolKind::Typedef
        ? expanded : found;
}

/*  Return the node that an alias names, or null, found at most once in a lookup.

    @code{.cpp}
    namespace lib { struct widget; }
    using item = lib::widget;
    using part = item;
    using index = int;
    @endcode
    `item` gives `lib::widget`, `part` gives `item`, which is another alias, and
    `index` gives null. The alias can also be a namespace alias or a
    using-declaration.
*/
template <LookupSource S>
typename S::Node
cachedAliasTarget(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const alias)
{
    using Node = typename S::Node;
    return computeOnce(state, state.aliasTargets, alias, [&](Node& result)
    {
        NodeAndText<Node> const target = source.aliasTarget(alias);
        if (!target.lookupFirst || target.text.empty())
        {
            result = target.node;
            return;
        }
        Node const found = resolveDeclaredName(
            source, state, source.parent(alias), target.text);
        // The lookup of a written name can find a symbol of the wrong kind. For
        // `namespace fs = files`, a function `files` is not the target
        auto const canBeTarget = [&](Node const node)
        {
            SymbolKind const kind = source.kind(node);
            if (source.kind(alias) == SymbolKind::NamespaceAlias)
            {
                return kind == SymbolKind::Namespace ||
                    kind == SymbolKind::NamespaceAlias;
            }
            // Functions and enumerators have no members to look in
            return source.kind(alias) != SymbolKind::Using ||
                kind == SymbolKind::Record ||
                kind == SymbolKind::Enum ||
                kind == SymbolKind::Typedef;
        };
        bool usable = found && found != alias && canBeTarget(found);
        // For `using item = box<int>;`, a lookup can find only the primary
        // template `box`, which is not the target when the project documents it
        if (Symbol const* const symbol = symbolOf(found);
            usable && symbol && !target.node &&
            mightGenerate(*symbol) &&
            target.text.find('<') != std::string::npos)
        {
            TemplateSignature const t = source.templ(found);
            usable = !t.present || !t.args.empty();
        }
        result = !usable ? target.node :
            symbolOf(found) ? found : joined(target.node, found);
        result = attachSpecializationEntryFromText(
            source, state, source.parent(alias), result, target.text);
    });
}

/*  Return the base classes of a record, found at most once in a lookup.

    @code{.cpp}
    namespace lib
    {
        struct shape;
        using figure = shape;
        struct circle : figure {};
    }
    @endcode
    `circle` gives one base, with the text `figure` and the node of
    `lib::shape`. A base that neither the corpus nor a tagfile has gets an
    empty node.

    The result leaves out the second one of two equal bases, one that is no class,
    and the record itself, which a tagfile can list by mistake.
*/
template <LookupSource S>
std::vector<NodeAndText<typename S::Node>> const&
cachedBaseClasses(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const record)
{
    using Node = typename S::Node;
    using Bases = std::vector<NodeAndText<Node>>;
    return computeOnce(state, state.bases, record, [&](Bases& result)
    {
        for (NodeAndText<Node> base: source.bases(record))
        {
            // A base such as `decltype(origin)` has no name to look up
            if (!base.node && base.text.empty())
            {
                continue;
            }
            if (base.lookupFirst)
            {
                Node const found = resolveDeclaredName(
                    source, state, source.parent(record), base.text);
                // For the base `wrap<int>`, an alias template here means that
                // its target is unknown. The alias alone would lose the
                // argument `int`
                bool const usable = found && !(symbolOf(record) &&
                    source.kind(found) == SymbolKind::Typedef);
                if (usable)
                {
                    base.node =
                        symbolOf(found) ? found : joined(base.node, found);
                }
                base.lookupFirst = false;
            }
            for (std::size_t step = 0; base.node && step < maxAliasDepth &&
                 (source.kind(base.node) == SymbolKind::Typedef ||
                  source.kind(base.node) == SymbolKind::Using); ++step)
            {
                base.node = cachedAliasTarget(source, state, base.node);
            }
            base.node = dropMismatchedSymbolOrEntry(source, state,
                attachSpecializationEntryFromText(
                    source, state, source.parent(record),
                    base.node, base.text));
            bool const isLeftOut = base.node && (base.node == record ||
                source.kind(base.node) != SymbolKind::Record ||
                std::ranges::contains(
                    result, base.node, &NodeAndText<Node>::node));
            if (!isLeftOut)
            {
                result.push_back(std::move(base));
            }
        }
    });
}

/*  Append the members that the base classes of a record have under a name.

    @code{.cpp}
    struct shape
    {
        shape();
        void draw();
    };
    struct circle : shape {};
    struct dot : circle {};
    @endcode
    For the scope `dot`, the name `draw` appends `shape::draw`: `circle` has no
    `draw`, so its bases are searched too. The name `shape` appends nothing,
    because a constructor is not inherited.

    @param visited The bases searched so far, so that a class that is a base
    twice gives its members once.
*/
template <LookupSource S>
void
appendInheritedMembersNamed(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope,
    ParsedRefComponent const& component,
    llvm::SmallVectorImpl<typename S::Node>& out,
    llvm::SmallVectorImpl<typename S::Node>& visited)
{
    using Node = typename S::Node;
    for (NodeAndText<Node> const& element:
         cachedBaseClasses(source, state, scope))
    {
        Node const base = element.node;
        if (!base || std::ranges::contains(visited, base))
        {
            continue;
        }
        visited.push_back(base);
        // The members of the base, with the enumerators of its unscoped enums
        llvm::SmallVector<Node, 8> own;
        for (Node const member: source.visibleMembers(base, component))
        {
            own.push_back(member);
        }
        std::string_view const baseName = source.name(base);
        llvm::erase_if(own, [&](Node const member)
        {
            // The constructor of `shape` has the name of the class. For a
            // class of the corpus, its entry is a page for `shape` itself
            if (symbolOf(scope) && !symbolOf(member))
            {
                return false;
            }
            std::string_view const memberName = source.name(member);
            return memberName == baseName || memberName.starts_with('~');
        });
        if (own.empty())
        {
            appendInheritedMembersNamed(
                source, state, base, component, out, visited);
        }
        out.append(own.begin(), own.end());
    }
}

/*  Append the names in a type that mean nothing in a scope, each one once.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <class T> using wrap = box<T*>;
    }
    @endcode
    Doxygen lists `wrap` with the type `box< T * >`, and without its parameter
    `class T`. In `lib`, `box` is a class and `T` is nothing, so `T` is
    appended. `expandAliasTemplate` takes it for the parameter.
*/
template <LookupSource S>
void
appendUnresolvedNames(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope,
    Type const& type,
    std::vector<std::string>& names)
{
    switch (type.Kind)
    {
    case TypeKind::Pointer:
        return appendUnresolvedNames(
            source, state, scope, *type.asPointer().PointeeType, names);
    case TypeKind::LValueReference:
        return appendUnresolvedNames(
            source, state, scope,
            *type.asLValueReference().PointeeType, names);
    case TypeKind::RValueReference:
        return appendUnresolvedNames(
            source, state, scope,
            *type.asRValueReference().PointeeType, names);
    case TypeKind::Array:
        return appendUnresolvedNames(
            source, state, scope, *type.asArray().ElementType, names);
    case TypeKind::Named:
    {
        NamedType const& named = type.asNamed();
        if (named.FundamentalType)
        {
            return;
        }
        Name const* outermost = &*named.Name;
        for (Name const* n = outermost; n;
             n = n->Prefix ? &**n->Prefix : nullptr)
        {
            outermost = n;
            if (!n->isSpecialization())
            {
                continue;
            }
            for (auto const& arg: n->asSpecialization().TemplateArgs)
            {
                if (arg->isType())
                {
                    appendUnresolvedNames(
                        source, state, scope, *arg->asType().Type, names);
                }
                else if (arg->isConstant())
                {
                    for (std::string_view const identifier:
                         identifiersInExpression(
                             arg->asConstant().Value.Written))
                    {
                        if (!resolveName(source, state, scope, identifier) &&
                            std::ranges::find(names, identifier) == names.end())
                        {
                            names.emplace_back(identifier);
                        }
                    }
                }
            }
        }
        if (!resolveName(source, state, scope, outermost->Identifier) &&
            std::ranges::find(names, outermost->Identifier) == names.end())
        {
            names.push_back(outermost->Identifier);
        }
        return;
    }
    default:
        return;
    }
}

/*  Return the type that an alias template with arguments stands for, or nothing.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <class T> using wrap = box<T*>;
    }
    @endcode
    For the alias `wrap` and the argument `int`, it gives `box<int*>`.

    Doxygen lists the type `box< T * >` of `wrap`, and not its parameters. The
    name `T` means nothing in `lib`, so it is the parameter. With two such
    names, their order is unknown, and the result is nothing.
*/
template <LookupSource S>
Optional<Polymorphic<Type>>
expandAliasTemplate(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const alias,
    std::vector<Polymorphic<TArg>> const& written)
{
    Optional<Polymorphic<Type>> const aliased = source.aliasedType(alias);
    if (!aliased || state.expansionDepth >= maxAliasDepth)
    {
        return std::nullopt;
    }
    TemplateSignature const view =
        cachedTemplateSignature(source, state, alias);
    if (view.present)
    {
        return detail::expandAliasTemplate(view.params, *aliased, written);
    }
    // A symbol always has its template parameters, so this one is no template
    if (symbolOf(alias))
    {
        return std::nullopt;
    }
    ScopeExitRestore const depth(
        state.expansionDepth, state.expansionDepth + 1);
    std::vector<std::string> names;
    appendUnresolvedNames(
        source, state, source.parent(alias), **aliased, names);
    if (names.size() != 1 || written.size() != 1)
    {
        return std::nullopt;
    }
    std::vector<Polymorphic<TParam>> params;
    for (std::string const& name: names)
    {
        Polymorphic<TParam> param(std::in_place_type<TypeTParam>);
        param->Name = name;
        params.push_back(std::move(param));
    }
    return detail::expandAliasTemplate(params, *aliased, written);
}

/*  Return the qualified name of an enumerator, without the name of an unscoped enum.

    @code{.cpp}
    namespace lib
    {
        enum color { red };
        enum class mode { fast };
    }
    @endcode
    `red` gives `lib::red`, as Doxygen lists it, and `fast` gives
    `lib::mode::fast`.
*/
template <LookupSource S>
std::string
qualifiedEnumeratorName(S const& source, typename S::Node const enumerator)
{
    using Node = typename S::Node;
    Node const enumeration = source.parent(enumerator);
    if (!enumeration || source.kind(enumeration) != SymbolKind::Enum)
    {
        return qualifiedName(source, enumerator);
    }
    Node const outer = source.parent(enumeration);
    if (!outer)
    {
        return qualifiedName(source, enumerator);
    }
    // The scope around an unscoped enum has its enumerators as members
    ParsedRefComponent component;
    component.Name = source.name(enumerator);
    bool isUnscoped = false;
    for (Node const member: source.visibleMembers(outer, component))
    {
        isUnscoped = isUnscoped || member == enumerator;
    }
    if (!isUnscoped)
    {
        return qualifiedName(source, enumerator);
    }
    std::string result = qualifiedName(source, outer);
    if (!result.empty())
    {
        result += "::";
    }
    result += source.name(enumerator);
    return result;
}

/*  Qualify a template argument that is the name of an enumerator or a variable.

    @code{.cpp}
    namespace lib
    {
        enum color { red };
        template <color C> struct box;
    }
    @endcode
    With `lib` as the context, the `red` of `box<red>` becomes `lib::red`, so
    that it is equal to the argument of `lib::box<lib::red>`. The parameter `C`
    does not change in the arguments of a partial specialization, and an
    expression such as `red + 1` never does.
*/
template <LookupSource S>
void
makeConstantCanonical(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string& written)
{
    using Node = typename S::Node;
    std::string_view const text = trim(written, " ");
    bool const isName = !text.empty() &&
        !isDigit(text.front()) &&
        std::ranges::all_of(text, [](char const c)
        {
            return isIdentifierContinuation(c) || c == ':';
        });
    MRDOCS_CHECK_OR(isName);
    MRDOCS_CHECK_OR(std::ranges::none_of(state.patternParams,
        [&](Polymorphic<TParam> const& param)
        {
            return param->Name == text;
        }));
    Node const found = resolveName(source, state, context, text);
    MRDOCS_CHECK_OR(found &&
        (source.kind(found) == SymbolKind::EnumConstant ||
         source.kind(found) == SymbolKind::Variable));
    std::string qualified = source.kind(found) == SymbolKind::EnumConstant
        ? qualifiedEnumeratorName(source, found)
        : qualifiedName(source, found);
    MRDOCS_CHECK_OR(!qualified.empty());
    written = std::move(qualified);
}

/*  Return template arguments in the one form that all the ways to write them have.

    @code{.cpp}
    namespace lib
    {
        struct text;
        using str = text;
        template <class T> struct box;
    }
    @endcode
    With `lib` as the context, the arguments of `box<str>`, `box<text>` and
    `box<lib::text>` all give `lib::text`.

    @param depth The number of aliases replaced on the way to these
    arguments, which has a limit.
    @param qualify Whether to qualify the names of types. When it is false,
    `str` gives `text`.
*/
template <LookupSource S>
std::vector<Polymorphic<TArg>>
canonicalArguments(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::vector<Polymorphic<TArg>> args,
    std::size_t const depth,
    bool const qualify)
{
    for (Polymorphic<TArg>& arg: args)
    {
        if (arg->isType())
        {
            arg->asType().Type = canonicalType(
                source, state, context, std::move(arg->asType().Type),
                depth, qualify);
        }
        else if (arg->isConstant())
        {
            makeConstantCanonical(
                source, state, context, arg->asConstant().Value.Written);
        }
    }
    return args;
}

/*  Return a type with every alias replaced by its target, and every name qualified.

    @code{.cpp}
    namespace lib
    {
        struct text;
        using str = text const;
        template <class T> struct box;
    }
    @endcode
    With `lib` as the context, `box<str>*` gives `lib::box<lib::text const>*`.

    A name with no node stays as written. When the context is an entry of a
    tagfile, a name with the ID of a symbol stays too, because the tagfile can
    list another class with that name.

    @param depth The number of aliases replaced on the way to this type,
    which has a limit.
    @param qualify Whether to qualify the names of types.
*/
template <LookupSource S>
Polymorphic<Type>
canonicalType(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    Polymorphic<Type> type,
    std::size_t const depth,
    bool const qualify)
{
    using Node = typename S::Node;
    if (type.valueless_after_move() || depth > 2 * maxAliasDepth)
    {
        return type;
    }
    switch (type->Kind)
    {
    case TypeKind::Pointer:
        type->asPointer().PointeeType = canonicalType(
            source, state, context, std::move(type->asPointer().PointeeType),
            depth, qualify);
        return type;
    case TypeKind::LValueReference:
        type->asLValueReference().PointeeType = canonicalType(
            source, state, context,
            std::move(type->asLValueReference().PointeeType), depth, qualify);
        return type;
    case TypeKind::RValueReference:
        type->asRValueReference().PointeeType = canonicalType(
            source, state, context,
            std::move(type->asRValueReference().PointeeType), depth, qualify);
        return type;
    case TypeKind::Array:
        type->asArray().ElementType = canonicalType(
            source, state, context, std::move(type->asArray().ElementType),
            depth, qualify);
        return type;
    case TypeKind::Named:
        break;
    default:
        return type;
    }
    NamedType& named = type->asNamed();
    Name& name = *named.Name;
    bool inPrefix = false;
    bool hasArguments = false;
    std::vector<std::string_view> parts;
    for (Name const* n = &name; n; n = n->Prefix ? &**n->Prefix : nullptr)
    {
        hasArguments = hasArguments || n->isSpecialization();
        inPrefix = inPrefix || (n != &name && n->isSpecialization());
        parts.push_back(n->Identifier);
    }
    // The template argument `traits<int>::value` can be a value and not a
    // type. It is compared with the text of a declaration, so its arguments
    // do not change. The same is true when nothing is found, since `value`
    // can be a member of a base class that no source has
    if (hasArguments)
    {
        Node const value =
            resolveName(source, state, context, joinOutermostFirst(parts));
        if (value
                ? isOneOf(source.kind(value),
                    {SymbolKind::Variable, SymbolKind::EnumConstant})
                : inPrefix)
        {
            return type;
        }
    }
    for (Name* n = &name; n; n = n->Prefix ? &**n->Prefix : nullptr)
    {
        if (n->isSpecialization())
        {
            auto& args = n->asSpecialization().TemplateArgs;
            args = canonicalArguments(
                source, state, context, std::move(args), depth, qualify);
        }
    }
    // A name such as `box<int>::item` does not change, and neither does
    // `int`
    if (inPrefix || named.FundamentalType)
    {
        return type;
    }
    // A name with an ID already has its symbol. A tagfile can list another
    // class with the same name
    if (name.id != SymbolID::invalid && context && !symbolOf(context))
    {
        return type;
    }
    Node found = resolveName(source, state, context, joinOutermostFirst(parts));
    if (!found)
    {
        return type;
    }
    if (source.kind(found) == SymbolKind::Using ||
        source.kind(found) == SymbolKind::NamespaceAlias)
    {
        if (Node const target = cachedAliasTarget(source, state, found))
        {
            found = target;
        }
    }
    // A tagfile lists `using node = ::node;` with the type `node`, which is
    // the name of the alias too. The other declaration is the target
    if (state.followingAliases.contains(found))
    {
        found = resolveNameExcept(
            source, state, context, joinOutermostFirst(parts), found);
        if (!found)
        {
            return type;
        }
    }
    if (source.kind(found) == SymbolKind::Typedef)
    {
        Optional<Polymorphic<Type>> target;
        if (name.isSpecialization())
        {
            target = expandAliasTemplate(
                source, state, found, name.asSpecialization().TemplateArgs);
        }
        else
        {
            target = source.aliasedType(found);
        }
        if (!target)
        {
            return type;
        }
        // In the partial specialization `box<wrap<T>>`, the `T` of the
        // argument is still a parameter in the target of `wrap`. The same is
        // true for the parameters of the class templates around the alias
        std::vector<Polymorphic<TParam>> passed;
        if (!state.patternParams.empty())
        {
            for (Node n = source.parent(found); n; n = source.parent(n))
            {
                if (source.kind(n) == SymbolKind::Record)
                {
                    TemplateSignature const t =
                        cachedTemplateSignature(source, state, n);
                    passed.insert(
                        passed.end(), t.params.begin(), t.params.end());
                }
            }
        }
        if (!state.patternParams.empty() && name.isSpecialization())
        {
            std::string arguments;
            for (Polymorphic<TArg> const& arg:
                 name.asSpecialization().TemplateArgs)
            {
                arguments += toString(*arg);
                arguments += ',';
            }
            std::vector<std::string_view> const identifiers =
                identifiersInExpression(arguments);
            for (Polymorphic<TParam> const& param: state.patternParams)
            {
                if (std::ranges::find(identifiers, param->Name) !=
                    identifiers.end())
                {
                    passed.push_back(param);
                }
            }
        }
        ScopeExitRestore const own(
            state.patternParams,
            std::span<Polymorphic<TParam> const>(passed));
        state.followingAliases.insert(found);
        Polymorphic<Type> next = canonicalType(
            source, state, source.parent(found), std::move(*target),
            depth + 1, qualify);
        state.followingAliases.erase(found);
        next->IsConst = next->IsConst || type->IsConst;
        next->IsVolatile = next->IsVolatile || type->IsVolatile;
        next->IsPackExpansion =
            next->IsPackExpansion || type->IsPackExpansion;
        return next;
    }
    if (source.kind(found) == SymbolKind::EnumConstant &&
        !(parts.size() == 1 && std::ranges::any_of(state.patternParams,
            [&](Polymorphic<TParam> const& param)
            {
                return param->Name == parts.front();
            })))
    {
        named.Name = makeQualifiedName(
            qualifiedEnumeratorName(source, found), nullptr);
        return type;
    }
    if (!qualify)
    {
        return type;
    }
    std::string const qualified = qualifiedName(source, found);
    if (qualified.empty() || qualified.find('<') != std::string::npos)
    {
        return type;
    }
    std::vector<Polymorphic<TArg>> args;
    if (name.isSpecialization())
    {
        args = std::move(name.asSpecialization().TemplateArgs);
    }
    bool const specialization = name.isSpecialization();
    named.Name = makeQualifiedName(
        qualified, specialization ? &args : nullptr);
    // With the ID of its symbol, the name is compared by ID and not by text
    if (Symbol const* const symbol = symbolOf(found))
    {
        named.Name->id = symbol->id;
    }
    return type;
}

/*  Return the node of a name, leaving out one of the declarations it can mean, or null.

    @code{.cpp}
    struct node;
    namespace lib { using node = ::node; }
    @endcode
    A tagfile can list `lib::node` as an alias with the type `node`. Read from
    `lib`, that name is the alias again. With the alias as `skip`, the result is
    the class.
*/
template <LookupSource S>
typename S::Node
resolveNameExcept(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string_view const text,
    typename S::Node const skip)
{
    using Node = typename S::Node;
    auto parsed = mrdocs::parse<ParsedRef>(text);
    if (!parsed || parsed->Components.empty())
    {
        return {};
    }
    makeArgumentsCanonical(source, state, context, *parsed);
    auto const& components = parsed->Components;
    ParsedRefComponent const& last = components.back();
    bool const outward = components.size() == 1 && !parsed->IsFullyQualified;
    Node scope{};
    if (outward)
    {
        scope = source.parent(skip);
    }
    else
    {
        std::string prefix = parsed->IsFullyQualified ? "::" : "";
        for (std::size_t i = 0; i + 1 < components.size(); ++i)
        {
            prefix += i ? "::" : "";
            prefix += components[i].Name;
        }
        scope = resolveName(source, state, context, prefix);
    }
    for (; scope; scope = outward ? source.parent(scope) : Node{})
    {
        llvm::SmallVector<Node, 8> found;
        appendMembersNamed(source, state, scope, last, found);
        llvm::erase_if(found, [&](Node const node)
        {
            return node == skip;
        });
        if (found.empty())
        {
            continue;
        }
        if (last.HasTemplateArguments)
        {
            if (std::optional<Node> const picked = pickSpecialization(
                    source, state, scope, std::span<Node const>(found), last))
            {
                return *picked;
            }
        }
        for (Node const node: found)
        {
            TemplateSignature const t =
                cachedTemplateSignature(source, state, node);
            if (!t.present || t.args.empty())
            {
                return node;
            }
        }
        return found.front();
    }
    return {};
}

/*  Return the node of a name, or the target of the alias template that it names, or null.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <> struct box<int>;
        template <class T> using wrap = box<T>;
        using item = box<int>;
    }
    @endcode
    With `lib` as the context, `wrap<int> const` gives the specialization
    `box<int>`, since the node of `wrap` would lose the argument. `item` gives
    the alias itself.

    The name can be a base class, which is one exact class. When the
    specialization is unknown, the primary template does not replace it.
*/
template <LookupSource S>
typename S::Node
resolveNameThroughAliasTemplate(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string_view const text)
{
    using Node = typename S::Node;
    std::string_view const stripped = removeConstVolatile(text);
    if (stripped.empty())
    {
        return {};
    }
    ScopeExitRestore const strict(state.permissive, false);
    Node found = resolveName(source, state, context, stripped);
    if (found && state.followingAliases.contains(found))
    {
        found = resolveNameExcept(source, state, context, stripped, found);
    }
    if (!found || source.kind(found) != SymbolKind::Typedef)
    {
        return found;
    }
    auto const parsed = mrdocs::parse<ParsedRef>(stripped);
    if (!parsed || parsed->Components.empty() ||
        !parsed->Components.back().HasTemplateArguments)
    {
        return found;
    }
    std::vector<Polymorphic<TArg>> const args = canonicalArguments(
        source, state, context, parsed->Components.back().TemplateArguments,
        0);
    if (Node const next = aliasTemplateTarget(source, state, found, args))
    {
        return next;
    }
    return found;
}

/*  Make the template arguments of a reference canonical, as `canonicalArguments` does.

    @code{.cpp}
    namespace lib
    {
        struct node;
        template <class T> struct box { void get(); };
    }
    @endcode
    With `lib` as the context, `box<node>::get` becomes `box<lib::node>::get`.
*/
template <LookupSource S>
void
makeArgumentsCanonical(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    ParsedRef& ref)
{
    for (ParsedRefComponent& component: ref.Components)
    {
        if (component.HasTemplateArguments)
        {
            component.TemplateArguments = canonicalArguments(
                source, state, context,
                std::move(component.TemplateArguments), 0);
        }
    }
}

/*  Return the node of a name, read from a context and the scopes around it, or null.

    @code{.cpp}
    namespace lib
    {
        struct widget;
        struct canvas { void draw(); };
    }
    @endcode
    With `canvas` or `draw` as the context, `widget` gives `lib::widget`. The
    name `::lib::widget` gives it too, from the global namespace.

    When the context is an entry of a tagfile, the lookup stays in the
    tagfiles.
*/
template <LookupSource S>
typename S::Node
resolveName(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string_view const text)
{
    using Node = typename S::Node;
    Node const written = nearestScope(source, context);
    if (!written)
    {
        return {};
    }
    bool const fromGlobal = text.starts_with("::");
    auto parsed = mrdocs::parse<ParsedRef>(
        fromGlobal ? text.substr(2) : text);
    if (!parsed)
    {
        return {};
    }
    makeArgumentsCanonical(source, state, written, *parsed);
    Node scope = written;
    for (Node n = written; fromGlobal && n; n = source.parent(n))
    {
        scope = n;
    }
    return lookupReferenceFromContext(source, state, scope, *parsed);
}

/*  Return the specialization of a class template that the arguments of a component name.

    @code{.cpp}
    template <class T> struct box;
    template <class T> struct box<T*>;
    template <> struct box<char>;
    @endcode
    With these three candidates, `box<char>` gives the third one, `box<int*>`
    gives `box<T*>`, and `box<int>` gives the primary template. A candidate can
    also be a using-declaration of the template.

    @return The specialization, null when it is unknown, or nothing when no
    candidate is a template.
*/
template <LookupSource S>
std::optional<typename S::Node>
pickSpecialization(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope,
    std::span<typename S::Node const> const candidates,
    ParsedRefComponent const& component)
{
    using Node = typename S::Node;
    std::vector<Node> introduced;
    for (Node const candidate: candidates)
    {
        Node target{};
        if (source.kind(candidate) == SymbolKind::Using &&
            (target = cachedAliasTarget(source, state, candidate)) &&
            source.kind(target) == SymbolKind::Record &&
            cachedTemplateSignature(source, state, target).present &&
            source.parent(target))
        {
            ParsedRefComponent named;
            named.Name = source.name(target);
            llvm::SmallVector<Node, 8> found;
            appendMembersNamed(
                source, state, source.parent(target), named, found);
            introduced.insert(introduced.end(), found.begin(), found.end());
        }
        else
        {
            introduced.push_back(candidate);
        }
    }
    if (introduced.size() != candidates.size())
    {
        return pickSpecialization(
            source, state, scope, std::span<Node const>(introduced),
            component);
    }
    SpecializationHooks<Node> hooks;
    hooks.followAliases = [&](
        std::vector<Polymorphic<TArg>> args,
        std::span<Polymorphic<TParam> const> const params)
    {
        std::vector<Polymorphic<TParam>> visible;
        if (!params.empty())
        {
            visible.assign(params.begin(), params.end());
            for (Node n = scope; n; n = source.parent(n))
            {
                if (source.kind(n) == SymbolKind::Record)
                {
                    TemplateSignature const t =
                        cachedTemplateSignature(source, state, n);
                    visible.insert(
                        visible.end(), t.params.begin(), t.params.end());
                }
            }
        }
        ScopeExitRestore const own(
            state.patternParams,
            std::span<Polymorphic<TParam> const>(visible));
        return canonicalArguments(
            source, state, scope, std::move(args), 0, false);
    };
    hooks.isRecord = [&](std::string const& text)
    {
        Node const found = resolveName(source, state, scope, text);
        return found && source.kind(found) == SymbolKind::Record;
    };
    SourceReader<S> const reader(source, state);
    return pickSpecializationAmong<Node>(
        reader, scope, candidates, component, hooks, state.permissive);
}

/*  Return the members of a scope with the name and the kind of a template.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <> struct box<char>;
        inline namespace v2 { struct box; }
    }
    @endcode
    For the template `box` of `lib`, they are the template and `box<char>`. The
    class of the inline namespace is not one of them.
*/
template <LookupSource S>
std::vector<typename S::Node>
templateAndSpecializations(
    S const& source,
    typename S::Node const scope,
    typename S::Node const found)
{
    using Node = typename S::Node;
    ParsedRefComponent component;
    component.Name = source.name(found);
    std::vector<Node> result;
    for (Node const member: source.visibleMembers(scope, component))
    {
        if (source.kind(member) == source.kind(found) &&
            source.parent(member) == scope)
        {
            result.push_back(member);
        }
    }
    return result;
}

/*  Return the functions that read the arguments of the specializations in a scope.

    @code{.cpp}
    namespace lib
    {
        struct node;
        using item = node;
        template <class T> struct box;
    }
    @endcode
    For `lib`, `followAliases` replaces the argument `item` by `node`, and
    `isRecord` returns true for the text `box`.
*/
template <LookupSource S>
SpecializationHooks<typename S::Node>
makeSpecializationHooks(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope)
{
    using Node = typename S::Node;
    SpecializationHooks<Node> hooks;
    hooks.followAliases = [&source, &state, scope](
        std::vector<Polymorphic<TArg>> args,
        std::span<Polymorphic<TParam> const>)
    {
        return canonicalArguments(
            source, state, scope, std::move(args), 0, false);
    };
    hooks.isRecord = [&source, &state, scope](std::string const& text)
    {
        Node const target = resolveName(source, state, scope, text);
        return target && source.kind(target) == SymbolKind::Record;
    };
    return hooks;
}

/*  Return the specializations of a class template in a tagfile, parsed at most once in a lookup.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <class T> struct box<T*>;
        template <> struct box<char>;
    }
    @endcode
    For the entry of any of the three, the set has all of them. The first call
    parses their arguments, and `state` keeps the set.
*/
template <LookupSource S>
SpecializationSet<typename S::Node> const&
cachedSpecializations(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope,
    typename S::Node const found)
{
    using Node = typename S::Node;
    SpecializedName<Node> const key{
        scope, std::string(source.name(found)), source.kind(found)};
    using Set = SpecializationSet<Node>;
    return computeOnce(state, state.specializations, key, [&](Set& result)
    {
        std::vector<Node> entries =
            templateAndSpecializations(source, scope, found);
        std::erase_if(entries, [&](Node const member)
        {
            return !cachedTemplateSignature(source, state, member).present;
        });
        SourceReader<S> const reader(source, state);
        result = buildSpecializationSet<Node>(
            reader, std::span<Node const>(entries),
            makeSpecializationHooks(source, state, scope));
    });
}

/*  Return the explicit specialization that a tagfile lists with the text of some arguments, or null.

    @code{.cpp}
    namespace lib
    {
        struct node;
        template <class T, class A = int> struct box;
        template <> struct box<node>;
    }
    @endcode
    For the reference `lib::box<lib::node>`, the arguments are `lib::node, int`,
    with the default one. The tagfile lists `box< node >`. These texts are
    tried in order, and the last one is the text of the entry:

    1. `lib::node, int`
    2. `node, int`, without the scope of the template
    3. `lib::node`, without the default argument
    4. `node`, without either

    Only an entry with the text is parsed, and not all the specializations.
    Its arguments are still compared, because the same text can mean another
    type.

    @param scope The scope of the template.
    @param entries The entries of the template and its specializations.
    @param primary The entry of the primary template, or null.
    @param arguments The arguments, with the default ones.
    @param writtenCount The number of arguments that the reference writes.
*/
template <LookupSource S>
typename S::Node
pickSpecializationEntryByText(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const scope,
    std::vector<typename S::Node> const& entries,
    typename S::Node const primary,
    std::vector<Polymorphic<TArg>> const& arguments,
    std::size_t const writtenCount)
{
    using Node = typename S::Node;
    auto const isPick = [&](Node const member)
    {
        TemplateSignature const templ =
            cachedTemplateSignature(source, state, member);
        MRDOCS_CHECK_OR(templ.primary && templ.params.empty(), false);
        SourceReader<S> const reader(source, state);
        SpecializationSet<Node> const set = callWithFreshNameState(state, [&]
        {
            std::vector<Node> pair{primary, member};
            std::erase(pair, Node{});
            return buildSpecializationSet<Node>(
                reader, std::span<Node const>(pair),
                makeSpecializationHooks(source, state, scope));
        });
        return member == pickFromSet<Node>(
            reader, scope, set, arguments, member, false);
    };
    auto const pickWithText = [&](std::string_view const text)
    {
        auto const it = std::ranges::find_if(entries, [&](Node const member)
        {
            return isSameIgnoringOptionalSpaces(
                       source.argumentsText(member), text) &&
                isPick(member);
        });
        return it == entries.end() ? Node{} : *it;
    };
    // The entry with the text of the first `count` arguments
    auto const pickOf = [&](std::size_t const count)
    {
        std::string qualified;
        for (Polymorphic<TArg> const& argument:
             std::span(arguments).first(count))
        {
            qualified += qualified.empty() ? "" : ", ";
            qualified += toString(*argument);
        }
        Node const picked = pickWithText(qualified);
        MRDOCS_CHECK_OR(!picked, picked);
        std::string const unqualified =
            removeScopeFromNames(qualified, qualifiedName(source, scope));
        return unqualified == qualified ? Node{} : pickWithText(unqualified);
    };
    Node const picked = pickOf(arguments.size());
    return picked || writtenCount == 0 || writtenCount >= arguments.size()
        ? picked
        : pickOf(writtenCount);
}

/*  Return the entry of the specialization that some arguments name.

    @code{.cpp}
    namespace lib
    {
        using count = int;
        template <class T> struct box;
        template <> struct box<count>;
    }
    @endcode
    For the entry `lib::box` and the argument `int`, no entry has the text
    `box< int >`. The arguments of every specialization are then parsed and
    compared, and the result is `box<count>`.

    @param found The entry of the template. Any other node is returned as it
    is.
    @param written The arguments.
    @param fallBackToPrimary Whether the result is the primary template, and
    not null, when the specialization is unknown.
*/
template <LookupSource S>
typename S::Node
pickSpecializationEntry(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const found,
    std::vector<Polymorphic<TArg>> const& written,
    bool const fallBackToPrimary)
{
    using Node = typename S::Node;
    Node const scope = source.parent(found);
    if (symbolOf(found) || !scope ||
        !cachedTemplateSignature(source, state, found).present ||
        (source.kind(found) != SymbolKind::Record &&
            source.kind(found) != SymbolKind::Concept))
    {
        return found;
    }
    std::vector<Node> const entries =
        templateAndSpecializations(source, scope, found);
    auto const isPrimary = [&](Node const member)
    {
        // The primary template has no arguments, so the others are not parsed
        return source.argumentsText(member).empty() &&
            cachedTemplateSignature(source, state, member).present &&
            !cachedTemplateSignature(source, state, member).primary;
    };
    auto const first = std::ranges::find_if(entries, isPrimary);
    Node const primary = first == entries.end() ? Node{} : *first;
    std::vector<Polymorphic<TArg>> const arguments = canonicalArguments(
        source, state, scope,
        primary
            ? detail::withDefaults(
                cachedTemplateSignature(source, state, primary).params, written)
            : written,
        0,
        false);
    if (Node const picked = pickSpecializationEntryByText(
            source, state, scope, entries, primary, arguments,
            written.size()))
    {
        return picked;
    }
    SourceReader<S> const reader(source, state);
    SpecializationSet<Node> const& set =
        cachedSpecializations(source, state, scope, found);
    return pickFromSet<Node>(
        reader, scope, set, arguments, found, fallBackToPrimary);
}

/*  Add the entry of a specialization to the symbol of its class template.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <> struct box<char> { void only(); };
    }
    @endcode
    The corpus of a project that uses the library can have a symbol for
    `lib::box` and none for `lib::box<char>`, which a tagfile lists. For the
    symbol and the component `box<char>`, the result has the symbol and the
    entry of `lib::box<char>`, where `only` is found.

    A node that no tagfile lists is returned as it is.

    @param node The node of the class template.
    @param component The component, with the template arguments.
    @param fallBackToPrimary Whether to add the entry of the primary template
    when the specialization is unknown.
*/
template <LookupSource S>
typename S::Node
attachSpecializationEntry(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const node,
    ParsedRefComponent const& component,
    bool const fallBackToPrimary)
{
    using Node = typename S::Node;
    if (!symbolOf(node) || !component.HasTemplateArguments ||
        source.kind(node) != SymbolKind::Record ||
        source.name(node) != component.Name)
    {
        return node;
    }
    ParsedRefComponent named;
    named.Name = component.Name;
    for (Node const member: source.visibleMembers(source.parent(node), named))
    {
        if (!symbolOf(member) &&
            cachedTemplateSignature(source, state, member).present)
        {
            // For `box<>`, the arguments are the default ones. The symbol
            // always has them, and the tagfile may not
            return joined(node, pickSpecializationEntry(
                source, state, member,
                component.TemplateArguments.empty()
                    ? detail::withDefaults(
                        cachedTemplateSignature(source, state, node).params, {})
                    : component.TemplateArguments,
                fallBackToPrimary));
        }
    }
    return node;
}

/*  Add the entry of a specialization to the symbol of its class template, from the text of a name.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <> struct box<char>;
    }
    using lib::box;
    struct widget : box<char> {};
    @endcode
    The using-declaration leads from the base of `widget` to the symbol of
    `lib::box`, which has no arguments. They are in the text `box<char>` of the
    base, which `attachSpecializationEntry` needs as a component.
*/
template <LookupSource S>
typename S::Node
attachSpecializationEntryFromText(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    typename S::Node const node,
    std::string_view const text)
{
    if (!symbolOf(node) || !text.ends_with('>'))
    {
        return node;
    }
    auto parsed = mrdocs::parse<ParsedRef>(text);
    if (!parsed || parsed->Components.empty())
    {
        return node;
    }
    makeArgumentsCanonical(source, state, context, *parsed);
    return attachSpecializationEntry(
        source, state, node, parsed->Components.back(), false);
}

/*  Return the node that an alias template with some arguments names, or null.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <> struct box<int>;
        template <class T> using wrap = box<T>;
    }
    @endcode
    For the alias `wrap` and the argument `int`, it gives the specialization
    `box<int>`.
*/
template <LookupSource S>
typename S::Node
aliasTemplateTarget(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const alias,
    std::vector<Polymorphic<TArg>> const& args)
{
    using Node = typename S::Node;
    if (state.followingAliases.size() >= maxAliasDepth)
    {
        return {};
    }
    Optional<Polymorphic<Type>> const expanded =
        expandAliasTemplate(source, state, alias, args);
    if (!expanded)
    {
        return {};
    }
    ScopeExitRestore const strict(state.permissive, false);
    state.followingAliases.insert(alias);
    Polymorphic<Type> const target = canonicalType(
        source, state, source.parent(alias), *expanded, 1);
    Node const next = resolveNameThroughAliasTemplate(
        source, state, source.parent(alias), toString(*target));
    state.followingAliases.erase(alias);
    return next;
}

/*  Return the node that the components of a reference name, with the first one found in one scope, or null.

    @code{.cpp}
    namespace lib
    {
        template <class T> struct box;
        template <> struct box<char> { void only(); };
    }
    @endcode
    A tagfile lists these classes. For the reference `lib::box<char>::only` and
    the global namespace:

    1. `lib` is a member of the global namespace.
    2. `box`, without its arguments, is a member of `lib`.
    3. The argument `char` picks the entry `box<char>`.
    4. `only` is a member of `box<char>`.

    @param current The scope of the first component, or the node of the first
    component when `lookUpFirst` is false.
    @param parsed The reference.
    @param start The index of the first component to find.
    @param lookUpFirst Whether the first component still has to be found.
    @param fallBackToPrimary Whether the primary template replaces a
    specialization that is unknown.
*/
template <LookupSource S>
typename S::Node
resolveComponents(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node current,
    ParsedRef const& parsed,
    std::size_t const start,
    bool const lookUpFirst,
    bool const fallBackToPrimary)
{
    using Node = typename S::Node;
    auto const& components = parsed.Components;
    for (std::size_t i = start; current && i < components.size(); ++i)
    {
        bool const isLast = i + 1 == components.size();
        if (i > start || lookUpFirst)
        {
            ParsedRefComponent member = components[i];
            member.HasTemplateArguments = false;
            member.TemplateArguments.clear();
            current = findMember(
                source, state, current, member, &parsed, isLast);
            if (!current)
            {
                return {};
            }
        }
        if (components[i].HasTemplateArguments && isLast &&
            source.kind(current) == SymbolKind::Function)
        {
            // For `get<int>(char)`, the parameter `char` picks the overload,
            // since the tagfile does not have the template arguments
            bool const hasParameters = parsed.HasFunctionParameters;
            Node const scope = source.parent(current);
            llvm::SmallVector<Node, 8> candidates;
            appendMembersNamed(source, state, scope, components[i], candidates);
            auto const [bestOverload, level] = bestMatch(
                source, state, scope, std::span<Node const>(candidates),
                components[i], &parsed, true);
            if (bestOverload &&
                source.kind(bestOverload) == SymbolKind::Function &&
                cachedTemplateSignature(source, state, bestOverload).present &&
                level >= (hasParameters ?
                    MatchLevel::FunctionParameters :
                    MatchLevel::TemplateArgs))
            {
                return bestOverload;
            }
            if (hasParameters)
            {
                ParsedRefComponent overload = components[i];
                overload.HasTemplateArguments = false;
                overload.TemplateArguments.clear();
                candidates.clear();
                appendMembersNamed(source, state, scope, overload, candidates);
                auto const [picked, pickedLevel] = bestMatch(
                    source, state, scope, std::span<Node const>(candidates),
                    overload, &parsed, true);
                if (picked &&
                    pickedLevel >= MatchLevel::FunctionParameters)
                {
                    return picked;
                }
                if (picked &&
                    pickedLevel >= MatchLevel::FunctionParametersSize)
                {
                    // No overload has these parameter types. The only one
                    // with the same number of parameters is the result
                    std::size_t sameSize = 0;
                    for (Node const member: candidates)
                    {
                        FunctionSignature const F =
                            cachedFunctionSignature(source, state, member);
                        sameSize += F.isFunction &&
                            cachedTemplateSignature(
                                source, state, member).args.empty() &&
                            F.paramCount() ==
                                parsed.FunctionParameters.size();
                    }
                    if (sameSize == 1)
                    {
                        return picked;
                    }
                }
            }
            return current;
        }
        if (components[i].HasTemplateArguments)
        {
            current = pickSpecializationEntry(
                source, state, current, components[i].TemplateArguments,
                fallBackToPrimary);
        }
    }
    return current;
}

/*  Return the node of a name with template arguments that a tagfile writes, or null.

    @code{.cpp}
    namespace lib
    {
        struct node;
        template <class T> struct box;
        template <> struct box<node> {};
        struct widget : box<node> {};
    }
    @endcode
    The tagfile lists the base `box< node >` of `widget`. With `lib` as the
    context, `node` is `lib::node` and `box` is `lib::box`. The argument then
    picks the specialization.

    With a class such as `box<node>` as the context, the name `box` means that
    class, and not the template.
*/
template <LookupSource S>
typename S::Node
resolveTagfileReference(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string_view const reference)
{
    using Node = typename S::Node;
    auto parsed = mrdocs::parse<ParsedRef>(reference);
    bool const hasArguments = parsed && std::ranges::any_of(
        parsed->Components, [](ParsedRefComponent const& c)
        {
            return c.HasTemplateArguments;
        });
    if (!hasArguments)
    {
        Node const found = resolveName(source, state, context, reference);
        if (!parsed || parsed->Components.size() != 1 ||
            parsed->IsFullyQualified || !found ||
            source.kind(found) != SymbolKind::Record ||
            !cachedTemplateSignature(source, state, found).present)
        {
            return found;
        }
        // Inside the class `box<node>`, the name `box` means that class
        for (Node s = context; s; s = source.parent(s))
        {
            if (source.kind(s) == SymbolKind::Record &&
                source.name(s) == source.name(found) &&
                source.parent(s) == source.parent(found))
            {
                return s;
            }
        }
        return found;
    }
    makeArgumentsCanonical(source, state, context, *parsed);
    auto const& components = parsed->Components;
    std::size_t const first = std::ranges::find_if(
        components, [](ParsedRefComponent const& c)
        {
            return c.HasTemplateArguments;
        }) - components.begin();
    std::string prefix = parsed->IsFullyQualified ? "::" : "";
    for (std::size_t i = 0; i <= first; ++i)
    {
        prefix += i ? "::" : "";
        prefix += components[i].Name;
    }
    Node const current = resolveName(source, state, context, prefix);
    return resolveComponents(
        source, state, current, *parsed, first, false, false);
}

/*  Return the node of a type that a tagfile writes, or null.

    It is `resolveTagfileReference` without the `const` and `volatile` at the
    two ends: the type `lib::node const` gives the class `lib::node`. The
    qualifiers of a function such as `lib::node::get() const` are part of its
    reference, so only a type can lose them.
*/
template <LookupSource S>
typename S::Node
resolveTagfileType(
    S const& source,
    LookupState<typename S::Node>& state,
    typename S::Node const context,
    std::string_view const type)
{
    return resolveTagfileReference(
        source, state, context, removeConstVolatile(type));
}

} // mrdocs::detail

#endif
