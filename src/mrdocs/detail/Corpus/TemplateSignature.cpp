//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/TemplateSignature.hpp>
#include <mrdocs/Metadata.hpp>
#include <algorithm>

namespace mrdocs::detail {

namespace {

/*  Return true when a template parameter has a type-constraint.

    Examples are `std::integral T` and `std::integral auto N`.

    A specialization constrained this way is written with the same
    arguments as an unconstrained one, so the matcher keeps it apart.
*/
bool
hasTypeConstraint(Polymorphic<TParam> const& param)
{
    if (param->Kind == TParamKind::Type)
    {
        return param->asType().Constraint.has_value();
    }
    if (param->Kind == TParamKind::Constant)
    {
        Type const& type = *param->asConstant().Type;
        return type.Kind == TypeKind::Auto &&
            type.asAuto().Constraint.has_value();
    }
    return false;
}

} // (anon)

TemplateSignature
templateSignature(Symbol const& symbol)
{
    TemplateSignature tv;
    visit(symbol, [&]<typename T>(T const& M)
    {
        if constexpr (requires { M.Template; })
        {
            if (M.Template)
            {
                TemplateInfo const& info = *M.Template;
                tv.present = true;
                tv.args = info.Args;
                tv.params = info.Params;
                // A project that specializes a template of a library may
                // hold no symbol for the template
                tv.primary = info.Primary || !info.Args.empty();
                tv.constrained = !info.Requires.Written.empty() ||
                    std::ranges::any_of(info.Params,
                        hasTypeConstraint);
                tv.implicit = M.Extraction == ExtractionMode::Dependency &&
                    info.Params.empty() && !info.Args.empty();
            }
        }
    });
    return tv;
}

} // mrdocs::detail
