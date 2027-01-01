//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/FunctionSignature.hpp>
#include <mrdocs/Metadata.hpp>
#include <concepts>
#include <span>

namespace mrdocs::detail {

FunctionSignature
functionSignature(Symbol const& symbol)
{
    FunctionSignature fv;
    visit(symbol, [&]<typename T>(T const& M)
    {
        if constexpr (std::same_as<T, FunctionSymbol>)
        {
            fv.overloadable = true;
            fv.isFunction = true;
            fv.overloadedOperator = M.OverloadedOperator;
            fv.funcClass = M.FuncClass;
            fv.returnType = &M.ReturnType;
            fv.params = std::span<Param const>{M.Params};
            fv.documented = static_cast<bool>(M.doc);
            fv.explicitObject = M.IsExplicitObjectMemberFunction;
            fv.variadic = M.IsVariadic;
            fv.refQualifier = M.RefQualifier;
            fv.isConst = M.IsConst;
            fv.isVolatile = M.IsVolatile;
            fv.noexceptInfo = &M.Noexcept;
        }
        else if constexpr (std::same_as<T, OverloadsSymbol>)
        {
            fv.overloadable = true;
            fv.overloadedOperator = M.OverloadedOperator;
            fv.funcClass = M.FuncClass;
            fv.returnType = &M.ReturnType;
        }
    });
    return fv;
}

} // mrdocs::detail
