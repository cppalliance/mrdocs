//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_NAME_NAMEBASE_HPP
#define MRDOCS_API_METADATA_NAME_NAMEBASE_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Metadata/Name/NameKind.hpp>
#include <mrdocs/Metadata/Symbol/SymbolID.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <functional>

namespace mrdocs {

/* Forward declarations
 */
#define INFO(Type) struct Type##Name;
#include <mrdocs/Metadata/Name/NameNodes.inc>

/** Represents a name for a named `Type`

    When the `Type` is a named type, this class
    represents the name of the type.

    It also includes the symbol ID of the named type,
    so that it can be referenced in the documentation.

    This allows the `Type` to store either a
    `Name` or a `SpecializationName`,
    which contains the arguments for a template specialization
    without requiring the application to extract an
    unnecessary symbol.
*/
struct MRDOCS_DECL Name
{
    /** The kind of name this is.
    */
    NameKind Kind;

    /** The SymbolID of the named symbol, if it exists.
    */
    SymbolID id = SymbolID::invalid;

    /** The unqualified name.
    */
    std::string Identifier;

    /** The parent name info, if any.

        This recursively includes information about
        the parent, such as the symbol ID and
        potentially template arguments, when
        the parent is a SpecializationName.

        This is particularly useful because the
        parent of `id` could be a primary template.
        In this case, the Prefix will contain
        this primary template information
        and the template arguments.
    */
    Optional<Polymorphic<struct Name>> Prefix = std::nullopt;

    /** Virtual destructor for polymorphic cleanup.
    */
    constexpr virtual ~Name() = default;

    /** Order names by kind, identifier and prefix, as they are written.

        The comparison does not read `id`: `a::widget` and `b::widget`, each
        named `widget`, are equal here. @ref isSameName tells whether two
        names name the same symbol.

        @return The order of the first part that differs, or `equal`.
    */
    std::strong_ordering
    operator<=>(Name const& other) const;

    /** Return true when two names have the same kind, identifier and prefix.

        As `<=>`, it does not read `id`: `widget` in `a` and `widget` in `b`
        are equal, even when each one names a class of its own namespace.

        # Complexity
        Linear in the length of the two names.
    */
    bool
    operator==(Name const& other) const
    {
        // A call of the member: `a <=> b` also considers the operator of
        // described types, which asks for the derived classes of `Name`
        // before their list is declared, and GCC keeps that answer
        return std::is_eq(this->operator<=>(other));
    }

    /** View as a const Name reference.
    */
    constexpr Name const& asName() const noexcept
    {
        return *this;
    }

    /** View as a mutable Name reference.
    */
    constexpr Name& asName() noexcept
    {
        return *this;
    }

    #define INFO(Type) constexpr bool is##Type() const noexcept { \
        return Kind == NameKind::Type; \
    }
#include <mrdocs/Metadata/Name/NameNodes.inc>

#define INFO(Type) \
    constexpr Type##Name const& as##Type() const noexcept { \
        if (Kind == NameKind::Type) \
            return reinterpret_cast<Type##Name const&>(*this); \
        MRDOCS_UNREACHABLE(); \
    }
#include <mrdocs/Metadata/Name/NameNodes.inc>

#define INFO(Type) \
    constexpr Type##Name & as##Type() noexcept { \
        if (Kind == NameKind::Type) \
            return reinterpret_cast<Type##Name&>(*this); \
        MRDOCS_UNREACHABLE(); \
    }
#include <mrdocs/Metadata/Name/NameNodes.inc>

#define INFO(Type) \
    constexpr Type##Name const* as##Type##Ptr() const noexcept { \
        if (Kind == NameKind::Type) { return reinterpret_cast<Type##Name const*>(this); } \
        return nullptr; \
    }
#include <mrdocs/Metadata/Name/NameNodes.inc>

#define INFO(Type) \
    constexpr Type##Name * as##Type##Ptr() noexcept { \
        if (Kind == NameKind::Type) { return reinterpret_cast<Type##Name *>(this); } \
        return nullptr; \
    }
#include <mrdocs/Metadata/Name/NameNodes.inc>

protected:
    /** Construct an identifier name.
    */
    constexpr
    Name() noexcept
        : Kind(NameKind::Identifier) {};

    /** Construct with an explicit name kind.
    */
    explicit
        constexpr
        Name(NameKind const kind) noexcept
        : Kind(kind) {}

    /** Copy and move a `Name`, for the derived classes.

        They are protected to prevent object slicing: no other code can
        copy the base alone.
    */
    Name(Name const&) = default;
    Name(Name&&) = default;
    Name& operator=(Name const&) = default;
    Name& operator=(Name&&) = default;
};

MRDOCS_DESCRIBE_STRUCT(
    Name,
    (),
    (Kind, id, Identifier, Prefix)
)

/** CRTP base that ties a concrete name to a fixed NameKind.
*/
template <NameKind K>
struct NameCommonBase : Name
{
    /** Static discriminator for the concrete name.
    */
    static constexpr NameKind kind_id = K;

    /** True when this concrete kind is an identifier.
        @return `true` if `kind_id` is `NameKind::Identifier`.
    */
    static constexpr bool isIdentifier()     noexcept { return K == NameKind::Identifier; }
    /** True when this concrete kind has template arguments.
        @return `true` if `kind_id` is `NameKind::Specialization`.
    */
    static constexpr bool isSpecialization() noexcept { return K == NameKind::Specialization; }

    MRDOCS_DESCRIBE_CLASS(NameCommonBase, (Name), ())

protected:
    /** Construct the base with the fixed kind.
    */
    constexpr NameCommonBase() noexcept
        : Name(K)
    {
    }

    /** Copy and move a `NameCommonBase`, for the derived classes.

        They are protected to prevent object slicing: no other code can
        copy the base alone.
    */
    NameCommonBase(NameCommonBase const&) = default;
    NameCommonBase(NameCommonBase&&) = default;
    NameCommonBase& operator=(NameCommonBase const&) = default;
    NameCommonBase& operator=(NameCommonBase&&) = default;
};

/** Convert the name to a human-readable string.
    @return The textual form of the name.
*/
MRDOCS_DECL
std::string
toString(Name const& N);


/** Compare two polymorphic names by visitor dispatch.
*/
MRDOCS_DECL
std::strong_ordering
operator<=>(Polymorphic<Name> const&, Polymorphic<Name> const&);

/** Equality for two polymorphic names.

    Declared here, next to `operator<=>`, and defined out of line in
    Name.cpp. It must be visible wherever `Polymorphic<Name>` is compared,
    so that `equality_comparable<Polymorphic<Name>>` holds (for example when
    an `Optional<Polymorphic<Name>>` member is compared through the
    `operator<=>` of described types). Keeping the body out of line also keeps it away from the
    kind registration hazard that a header-inline body would hit (see
    Name.cpp).
*/
MRDOCS_DECL
bool
operator==(Polymorphic<Name> const&, Polymorphic<Name> const&);

/** How two names are judged equal when comparing types.

    The default is @ref isSameName: the same symbol, or the same spelling
    for a name that names no symbol.
*/
using NameEquality = std::function<bool(Name const&, Name const&)>;

/** Determine whether two extracted names are the same name.

    Two names are the same when they name the same symbol. A name that
    names no symbol, a fundamental type or a template parameter, is
    compared as written, prefix by prefix. This is the default equality
    used when comparing types and template arguments.

    @param a One name
    @param b The other name
    @return Whether the two names are the same
*/
MRDOCS_DECL
bool
isSameName(Name const& a, Name const& b);

} // mrdocs

#endif
