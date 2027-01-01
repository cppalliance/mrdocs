//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_NAME_SPECIALIZATIONNAME_HPP
#define MRDOCS_API_METADATA_NAME_SPECIALIZATIONNAME_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Metadata/Name/NameBase.hpp>
#include <mrdocs/Metadata/TArg.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>

namespace mrdocs {

/** Represents a (possibly qualified) symbol name with template arguments.
*/
struct MRDOCS_VISIBLE SpecializationName final
    : NameCommonBase<NameKind::Specialization>
{
    /** The template arguments.
    */
    std::vector<Polymorphic<TArg>> TemplateArgs;

    /** The ID of the instantiation, when it is extracted.

        For the base `box<char*>`, it is the ID of `box<char*>`, with the
        members that a derived class inherits. The `id` of the name is that of
        the template the arguments select, such as `box<T*>`.
    */
    SymbolID specializationID = SymbolID::invalid;

    /** Construct an empty specialization name.
    */
    constexpr
    SpecializationName() noexcept = default;

    /** Compare specialization names by base name and template arguments.

        It reads neither `id` nor `specializationID`: `box<int>` in the
        namespace `a` and `box<int>` in `b` are equal, even when each
        namespace declares a `box` of its own.

        # Complexity
        Linear in the size of the two names.
    */
    auto
    operator<=>(SpecializationName const& other) const
    {
        // A call of the member: `a <=> b` also considers the operator of
        // described types, which asks for the derived classes of `Name`
        // before their list is declared, and GCC keeps that answer
        if (auto const r = asName().operator<=>(other.asName());
            !std::is_eq(r))
        {
            return r;
        }
        return TemplateArgs <=> other.TemplateArgs;
    }

    /** Return `true` when two specialization names compare equal with `<=>`.
    */
    bool
    operator==(SpecializationName const& other) const
    {
        // A call of the member, as in `<=>`: `*this <=> other` asks if this
        // class describes its members before the macro below describes them
        return std::is_eq(this->operator<=>(other));
    }
};

MRDOCS_DESCRIBE_STRUCT(SpecializationName, (NameCommonBase<NameKind::Specialization>), (TemplateArgs))

} // mrdocs

#endif // MRDOCS_API_METADATA_NAME_SPECIALIZATIONNAME_HPP
