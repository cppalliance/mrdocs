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

#include <mrdocs/detail/Corpus/SymbolSet.hpp>

namespace mrdocs::detail {

std::size_t
PolymorphicSymbolHasher::
operator()(
    Polymorphic<Symbol> const& I) const
{
    MRDOCS_ASSERT(!I.valueless_after_move());
    return std::hash<SymbolID>()(I->id);
}

std::size_t
PolymorphicSymbolHasher::
operator()(
    SymbolID const& id) const
{
    return std::hash<SymbolID>()(id);
}

bool
PolymorphicSymbolEqual::
operator()(
    Polymorphic<Symbol> const& a,
    Polymorphic<Symbol> const& b) const
{
    MRDOCS_ASSERT(!a.valueless_after_move() && !b.valueless_after_move());
    return a->id == b->id;
}

bool
PolymorphicSymbolEqual::
operator()(
    Polymorphic<Symbol> const& a,
    SymbolID const& b) const
{
    MRDOCS_ASSERT(!a.valueless_after_move());
    return a->id == b;
}

bool
PolymorphicSymbolEqual::
operator()(
    SymbolID const& a,
    Polymorphic<Symbol> const& b) const
{
    MRDOCS_ASSERT(!b.valueless_after_move());
    return b->id == a;
}

} // mrdocs::detail
