//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_NAME_HPP
#define MRDOCS_API_METADATA_NAME_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Metadata/Name/IdentifierName.hpp>
#include <mrdocs/Metadata/Name/NameBase.hpp>
#include <mrdocs/Metadata/Name/SpecializationName.hpp>
#include <mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>
#include <mrdocs/Support/TypeTraits/Visitor.hpp>

namespace mrdocs {

// The classes derived from Name. Each one derives from it, so `NameBase.hpp`
// declares the base alone, and this list is what lets `visit` and the
// comparisons reach a derived class through a reference to Name.
#define INFO(X) MRDOCS_DERIVED_ENTRY(Name, X##Name)
MRDOCS_DESCRIBE_DERIVED_BEGIN(Name)
#include <mrdocs/Metadata/Name/NameNodes.inc>
MRDOCS_DESCRIBE_DERIVED_END(Name)

static_assert(tagged_hierarchy<Name>);

} // mrdocs

#endif
