//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_FUNCTIONSIGNATURE_HPP
#define MRDOCS_API_DETAIL_CORPUS_FUNCTIONSIGNATURE_HPP

#include <mrdocs/Metadata/Specifiers/NoexceptInfo.hpp>
#include <mrdocs/Metadata/Specifiers/OperatorKind.hpp>
#include <mrdocs/Metadata/Specifiers/ReferenceKind.hpp>
#include <mrdocs/Metadata/Symbol/FunctionClass.hpp>
#include <mrdocs/Metadata/Symbol/Param.hpp>
#include <mrdocs/Metadata/Type.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <concepts>
#include <cstddef>
#include <memory>
#include <span>
#include <type_traits>
#include <variant>

namespace mrdocs {

struct Symbol;

namespace detail {

/** The parts of a function that a lookup compares with a reference, from a symbol or a tagfile entry.

    @code{.cpp}
    struct box
    {
        void resize(int width, int height) const;
        operator bool() const;
    };
    @endcode

    `toBool` is the symbol of `box::operator bool`:
    @code{.cpp}
    FunctionSignature const signature = functionSignature(toBool);
    std::size_t const count = signature.paramCount();
    assert(signature.isFunction);
    assert(signature.funcClass == FunctionClass::Conversion);
    assert(signature.isConst);
    assert(count == 0);
    @endcode

    A tagfile has the text `(int width, int height) const` for `resize`. The
    signature owns the types parsed from it.

    An overload set has only `overloadable`, `overloadedOperator`, `funcClass`
    and `returnType`. Every member has its default value for a declaration of
    another kind.
*/
struct FunctionSignature
{
    /** Whether the declaration is a function or an overload set.
    */
    bool overloadable = false;

    /** Whether the declaration is a function, and not an overload set.
    */
    bool isFunction = false;

    /** The operator that the function overloads, or `OperatorKind::None`.
    */
    OperatorKind overloadedOperator = OperatorKind::None;

    /** The class of the function: `FunctionClass::Conversion` for `operator bool`.
    */
    FunctionClass funcClass = FunctionClass::Normal;

    /** The return type, or null.

        It is the target type of a conversion function: `bool` for
        `operator bool`. For a tagfile entry, only a conversion function has it.
    */
    Polymorphic<Type> const* returnType = nullptr;

    /** The parameters of a symbol, or the parameter types parsed from a tagfile.

        `paramCount` and `paramType` read either of them.
    */
    std::variant<
        std::span<Param const>,
        std::span<Polymorphic<Type> const>> params;

    /** Whether the function has a documentation comment.
    */
    bool documented = false;

    /** Whether the first parameter is a `this` parameter, as in `void f(this box&)`.
    */
    bool explicitObject = false;

    /** Whether the parameters end with `...`, as in `void f(int, ...)`.
    */
    bool variadic = false;

    /** The ref-qualifier: `ReferenceKind::LValue` for `void f() &`.
    */
    ReferenceKind refQualifier = ReferenceKind::None;

    /** Whether the function is `const`.
    */
    bool isConst = false;

    /** Whether the function is `volatile`.
    */
    bool isVolatile = false;

    /** The `noexcept` of the function, or null when the declaration is no function.
    */
    NoexceptInfo const* noexceptInfo = nullptr;

    /** The owner of the types and of the `noexcept`, or null for a symbol, which has them itself.

        A signature parsed from a tagfile owns them. Its copies share the owner.
    */
    std::shared_ptr<void const> storage;

    /** Return the number of parameters, which is 0 for an overload set.
    */
    std::size_t
    paramCount() const noexcept
    {
        return std::visit(
            [](auto const& p) { return p.size(); }, params);
    }

    /** Return the type of the parameter at a position.

        For `void resize(int width, int height)`, both are `int`.

        @pre `i < paramCount()`.
    */
    Polymorphic<Type> const&
    paramType(std::size_t i) const
    {
        MRDOCS_ASSERT(i < paramCount());
        return std::visit(
            [i](auto const& p) -> Polymorphic<Type> const&
            {
                using P = std::remove_cvref_t<decltype(p)>;
                if constexpr (std::same_as<P, std::span<Param const>>)
                {
                    return p[i].Type;
                }
                else
                {
                    return p[i];
                }
            },
            params);
    }
};

/*  Return the signature of a function or of an overload set.

    @param symbol The symbol. A symbol of another kind gives a signature with
    the default values.
*/
MRDOCS_DECL
FunctionSignature
functionSignature(Symbol const& symbol);

} // detail

} // mrdocs

#endif // MRDOCS_API_DETAIL_CORPUS_FUNCTIONSIGNATURE_HPP
