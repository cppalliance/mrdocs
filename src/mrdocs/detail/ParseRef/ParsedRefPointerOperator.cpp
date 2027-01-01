//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "ParsedRefPointerOperator.hpp"
#include "ParseRefChars.hpp"
#include "ParseRefResult.hpp"
#include "ParsedRefCvQualifiers.hpp"
#include "ParsedRefNestedNameSpecifier.hpp"
#include "ParsedRefPointerAnnotations.hpp"
#include "ParsedRefSpaces.hpp"
#include <mrdocs/Metadata/Name.hpp>
#include <utility>

namespace mrdocs::detail {

ParseResult
parse(
    char const* const first,
    char const* const last,
    ParsedRefPointerOperator& value)
{
    using Kind = ParsedRefPointerOperator::Kind;
    ParsedRefPointerOperator result;
    ParsedRefPointerAnnotations annotations;
    // https://en.cppreference.com/w/cpp/language/reference
    if (startsWith(first, last, "&&"))
    {
        result.Operator = Kind::RValueReference;
        value = std::move(result);
        return parse(first + 2, last, annotations);
    }
    if (startsWith(first, last, "&"))
    {
        result.Operator = Kind::LValueReference;
        value = std::move(result);
        return parse(first + 1, last, annotations);
    }
    // https://en.cppreference.com/w/cpp/language/pointer
    char const* it = first;
    if (it == last || *it != '*')
    {
        ParsedRefNestedNameSpecifier scopes;
        ParseResult const read = parse(first, last, scopes);
        if (!read)
        {
            return read;
        }
        ParsedRefSpaces spaces;
        it = parse(read.ptr, last, spaces).ptr;
        if (it == last || *it != '*')
        {
            return mismatch(first);
        }
        result.Operator = Kind::MemberPointer;
        NamedType parent;
        parent.Name = std::move(*scopes.Scope);
        result.ParentType = Polymorphic<Type>(std::move(parent));
    }
    ParsedRefCvQualifiers qualifiers;
    ParseResult const read = parse(
        parse(it + 1, last, annotations).ptr, last, qualifiers);
    if (!read)
    {
        return read;
    }
    result.IsConst = qualifiers.IsConst;
    result.IsVolatile = qualifiers.IsVolatile;
    value = std::move(result);
    return parse(read.ptr, last, annotations);
}

void
applyPointerOperator(
    ParsedRefPointerOperator&& pointer,
    Polymorphic<Type>& type)
{
    switch (pointer.Operator)
    {
    case ParsedRefPointerOperator::Kind::RValueReference:
    {
        RValueReferenceType reference;
        reference.PointeeType = std::move(type);
        type = Polymorphic<Type>(std::move(reference));
        return;
    }
    case ParsedRefPointerOperator::Kind::LValueReference:
    {
        LValueReferenceType reference;
        reference.PointeeType = std::move(type);
        type = Polymorphic<Type>(std::move(reference));
        return;
    }
    case ParsedRefPointerOperator::Kind::Pointer:
    {
        PointerType result;
        result.PointeeType = std::move(type);
        type = Polymorphic<Type>(std::move(result));
        break;
    }
    case ParsedRefPointerOperator::Kind::MemberPointer:
    {
        MemberPointerType result;
        result.PointeeType = std::move(type);
        result.ParentType = std::move(*pointer.ParentType);
        type = Polymorphic<Type>(std::move(result));
        break;
    }
    }
    type->IsConst = pointer.IsConst;
    type->IsVolatile = pointer.IsVolatile;
}

} // mrdocs::detail
