//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "isAmbiguousWithInlineMember.hpp"
#include "aliasedNamespace.hpp"
#include "areAliasesOfSame.hpp"
#include "forEachNested.hpp"
#include "replaceAliases.hpp"
#include <mrdocs/Metadata.hpp>

namespace mrdocs::detail {

namespace {

// Whether an alias is only another name for a symbol
//
// Here `lib::S` and `lib::R` name the class `lib::v2::S`, and `lib::C` names
// another type, `S const`:
//
//     namespace lib {
//     inline namespace v2 { struct S; }
//     using S = v2::S;
//     using R = S;
//     using C = v2::S const;
//     }
//
// The alias can also be a namespace alias, such as `namespace n = v2`.
bool
isAliasOf(Corpus const& corpus, Symbol const& alias, Symbol const& symbol)
{
    if (alias.isNamespaceAlias())
    {
        return aliasedNamespace(corpus, alias.asNamespaceAlias()) == symbol.id;
    }
    MRDOCS_CHECK_OR(alias.isTypedef(), false);
    MRDOCS_CHECK_OR(!alias.asTypedef().Template, false);
    Polymorphic<Type> type = alias.asTypedef().Type;
    replaceAliases(corpus, type);
    return type->isNamed() && !type->IsConst && !type->IsVolatile &&
        type->asNamed().Name->isIdentifier() &&
        type->namedSymbol() == symbol.id;
}

// Whether two functions with one name have the same signature
//
// With `using I = int`, the first two are the same overload, and the third is
// another one:
//
//     void draw(int);
//     void draw(I);
//     void draw(char const*);
//
// The return type and the requires-clause count in a function template, so
// these are two overloads:
//
//     template<class T> void draw(T) requires (sizeof(T) == 1);
//     template<class T> void draw(T) requires (sizeof(T) == 2);
//
// Two templates that differ only in the name of a parameter, `T` in one and
// `U` in the other, are the same overload in C++. This function gives false
// for them.
bool
isSameOverload(Corpus const& corpus, FunctionSymbol a, FunctionSymbol b)
{
    MRDOCS_CHECK_OR(a.Params.size() == b.Params.size(), false);
    MRDOCS_CHECK_OR(a.Requires == b.Requires, false);
    for (FunctionSymbol* const function : {&a, &b})
    {
        forEachNested<Polymorphic<Type>>(
            *function, [&](Polymorphic<Type>& type)
        {
            replaceAliases(corpus, type);
        });
    }
    return sameSignature(a, b) &&
        (!a.Template || a.ReturnType == b.ReturnType);
}

} // (anon)

bool
isAmbiguousWithInlineMember(
    Corpus const& corpus, Symbol const& inlineMember, Symbol const& other)
{
    if (inlineMember.isUsing() || other.isUsing())
    {
        return false;
    }
    if (inlineMember.isFunction() && other.isFunction())
    {
        return isSameOverload(
            corpus, inlineMember.asFunction(), other.asFunction());
    }
    if ((inlineMember.isTypedef() && other.isTypedef()) ||
        (inlineMember.isNamespaceAlias() && other.isNamespaceAlias()))
    {
        return !areAliasesOfSame(corpus, inlineMember, other);
    }
    return !isAliasOf(corpus, inlineMember, other) &&
        !isAliasOf(corpus, other, inlineMember);
}

} // mrdocs::detail
