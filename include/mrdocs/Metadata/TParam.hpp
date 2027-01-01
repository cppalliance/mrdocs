//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_TPARAM_HPP
#define MRDOCS_API_METADATA_TPARAM_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Metadata/TParam/ConstantTParam.hpp>
#include <mrdocs/Metadata/TParam/TParamBase.hpp>
#include <mrdocs/Metadata/TParam/TemplateTParam.hpp>
#include <mrdocs/Metadata/TParam/TypeTParam.hpp>
#include <mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>
#include <mrdocs/Support/TypeTraits/Visitor.hpp>

namespace mrdocs {

// The classes derived from TParam. Each one derives from it, so
// `TParamBase.hpp` declares the base alone, and this list is what lets
// `visit` and the comparisons reach a derived class through a reference to
// TParam.
#define INFO(X) MRDOCS_DERIVED_ENTRY(TParam, X##TParam)
MRDOCS_DESCRIBE_DERIVED_BEGIN(TParam)
#include <mrdocs/Metadata/TParam/TParamInfoNodes.inc>
MRDOCS_DESCRIBE_DERIVED_END(TParam)

/** Compare polymorphic template parameters.
*/
MRDOCS_DECL
std::strong_ordering
operator<=>(Polymorphic<TParam> const& lhs, Polymorphic<TParam> const& rhs);

/** Equality helper for polymorphic template parameters.
*/
inline
bool
operator==(Polymorphic<TParam> const& lhs, Polymorphic<TParam> const& rhs) {
    return lhs <=> rhs == std::strong_ordering::equal;
}

static_assert(tagged_hierarchy<TParam>);

} // mrdocs

#endif
