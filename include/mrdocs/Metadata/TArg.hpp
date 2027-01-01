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

#ifndef MRDOCS_API_METADATA_TARG_HPP
#define MRDOCS_API_METADATA_TARG_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Metadata/TArg/ConstantTArg.hpp>
#include <mrdocs/Metadata/TArg/TArgBase.hpp>
#include <mrdocs/Metadata/TArg/TemplateTArg.hpp>
#include <mrdocs/Metadata/TArg/TypeTArg.hpp>
#include <mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>
#include <mrdocs/Support/TypeTraits/Visitor.hpp>

namespace mrdocs {

// The classes derived from TArg. Each one derives from it, so `TArgBase.hpp`
// declares the base alone, and this list is what lets `visit` and the
// comparisons reach a derived class through a reference to TArg.
#define INFO(X) MRDOCS_DERIVED_ENTRY(TArg, X##TArg)
MRDOCS_DESCRIBE_DERIVED_BEGIN(TArg)
#include <mrdocs/Metadata/TArg/TArgInfoNodes.inc>
MRDOCS_DESCRIBE_DERIVED_END(TArg)

static_assert(tagged_hierarchy<TArg>);

/** Compare two template arguments for equality.

    - Two types compare with @ref isEqual: cv-qualifiers count and arrays do
      not decay.
    - Two constants compare by their written value.
    - A constant equals a type written as its value, since a reference
      cannot tell them apart.

    @param lhs One template argument
    @param rhs The other template argument
    @param sameName How two names are judged equal
    @return Whether the two template arguments are equal
*/
MRDOCS_DECL
bool
isEqual(
    Polymorphic<TArg> const& lhs,
    Polymorphic<TArg> const& rhs,
    NameEquality const& sameName);

/// @copydoc isEqual(Polymorphic<TArg> const&, Polymorphic<TArg> const&, NameEquality const&)
MRDOCS_DECL
bool
isEqual(
    Polymorphic<TArg> const& lhs,
    Polymorphic<TArg> const& rhs);

} // mrdocs

#endif
