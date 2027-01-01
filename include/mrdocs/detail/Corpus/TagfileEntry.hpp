//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_TAGFILEENTRY_HPP
#define MRDOCS_API_DETAIL_CORPUS_TAGFILEENTRY_HPP

#include <mrdocs/ADT/Nullable.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Metadata/Symbol/SymbolKind.hpp>
#include <mrdocs/detail/Corpus/StringPool.hpp>
#include <cstdint>
#include <limits>
#include <utility>

namespace mrdocs::detail::tagfile {

/*  The position of an entry in the entries of a `TagfileIndex`.

    It is its own type so a `std::uint32_t` and an `EntryIndex` cannot be
    mixed by mistake. A disengaged `Optional<EntryIndex>` holds the
    sentinel in the same four bytes.
*/
enum class EntryIndex : std::uint32_t
{
};

} // mrdocs::detail::tagfile

namespace mrdocs {

/*  The null state of a `detail::tagfile::EntryIndex`, so an `Optional` of one takes four bytes.

    The null value is the largest `std::uint32_t`, a position no index
    reaches. Without these traits, `TagfileEntry` would grow past its 20
    bytes.
*/
template <>
struct sentinel_traits<detail::tagfile::EntryIndex>
{
    /*  Return the null position, the largest `std::uint32_t`.
    */
    static constexpr detail::tagfile::EntryIndex
    sentinel() noexcept
    {
        return static_cast<detail::tagfile::EntryIndex>(
            std::numeric_limits<std::uint32_t>::max());
    }

    /*  Return whether `v` is the null position.
    */
    static constexpr bool
    is_sentinel(detail::tagfile::EntryIndex const& v) noexcept
    {
        return v == sentinel();
    }
};

} // mrdocs

namespace mrdocs::detail::tagfile {

static_assert(
    Optional<EntryIndex>::is_inlined() && sizeof(Optional<EntryIndex>) == 4,
    "Optional<EntryIndex> must inline its sentinel in 4 bytes");

/*  One yes-or-no fact about a `TagfileEntry` that its XML kind does not carry.

    Storing the facts saves a later read from parsing the text of the entry
    again. The entry of `<name>lib::box&lt; int &gt;</name>`, once its
    compound is read, has `specialization | compoundRead`.
*/
enum class EntryFlags : std::uint16_t
{
    /*  The flag of namespace entry inferred from another entry.

        A tagfile that lists the class `lib::thing::inner` and no compound
        named `lib::thing` still needs an entry for `lib::thing`, the scope
        of `inner`:

        @code{.xml}
        <compound kind="class">
          <name>lib::thing::inner</name>
          <filename>inner.html</filename>
        </compound>
        @endcode

        `TagfileIndex::insert` adds that entry temporarily as a namespace with this flag,
        and clears it when a compound of a later entry explicitly names the scope.

        A class compound turns the entry into a record then:

        @code{.xml}
        <compound kind="class">
          <name>lib::thing</name>
          <filename>thing.html</filename>
          <base>lib::base_t</base>
        </compound>
        @endcode

        Without the flag, the entry a namespace compound added and the one
        only implied would look the same, and `lib::thing` would stay a
        namespace with no bases when the tagfile of `inner` is read first.
    */
    inferredNamespace = 1u << 0,

    /*  The flag of an `enum class` that lists its enumerators.

        `TagfileIndex::insert` classifies it from how Doxygen writes it: the
        `enumeration` member of an `enum class` has an `<enumvalue>` child
        per enumerator, and the member of a plain `enum` as `<member
        kind="enumvalue">` elements of the surrounding scope. The source
        declares the enumerators of `color` as `enum class color { red, green };`:

        @code{.xml}
        <member kind="enumeration">
          <name>color</name>
          <enumvalue file="classlib_1_1widget.html">red</enumvalue>
          <enumvalue file="classlib_1_1widget.html">green</enumvalue>
          ...
        </member>
        @endcode

        `TagfileIndex::insert` sets the flag for an `enumeration` member that
        lists an enumerator, and `TagfileIndex::nextTransparent` reads it to
        leave a scoped enumeration out of the scopes a lookup
        steps into, which is how `lib::widget::red` stays unreachable while
        `one`, the enumerator of the plain `enum plain`, is found in
        `lib::widget`.

        An `enum class` with no enumerator has no `<enumvalue>` child and
        gets no flag, which is harmless because it has no enumerator to name
        through it.
    */
    scopedEnum = 1u << 1,

    /*  The flag of a name written with a template argument list.

        The compound of a tagfile writes it as `lib::box&lt; int &gt;`, which
        `TagfileIndex::insert` splits into the name `box` and the arguments `int`:

        @code{.xml}
        <compound kind="struct">
          <name>lib::box&lt; int &gt;</name>
          <filename>structlib_1_1box_3_01int_01_4.html</filename>
        </compound>
        @endcode

        The entry takes the name `box` and this flag, and
        `TagfileIndex::insert` keeps the arguments (`int` for `lib::box<int>`,
        and ` int ` for `lib::box&lt; int &gt;`) in
        `TagfileIndex::specializationArgumentTexts_`, which a lookup parses
        when it compares the entry with the arguments of a reference.
    */
    specialization = 1u << 2,

    /*  The flag of a conversion function.

        A conversion function is a function with the name written as
        `operator` and a type. The tagfile writes the member
        `lib::widget::operator bool` with `<name>operator bool</name>`;
        `TagfileIndex::insert` parses the name,
        `ParsedRefComponent::isConversion` is true for the last component,
        and the entry takes this flag:

        @code{.xml}
        <member kind="function">
          <name>operator bool</name>
          <anchorfile>classlib_1_1widget.html</anchorfile>
          <arglist>() const</arglist>
        </member>
        @endcode
    */
    conversion = 1u << 3,

    /*  The flag of a record or concept once its `<compound>` is read.

        A namespace compound names the compounds under it as
        `<class>` children, so `TagfileIndex::insert` creates the entry `lib::box`
        before it reads the compound of `lib::box`:

        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <class kind="struct">lib::box</class>
        </compound>
        @endcode

        The compound of `lib::box` then later carries its template parameter, and
        `TagfileIndex::insert` keeps `class T` in
        `TagfileIndex::templateParameterTexts_` and sets this flag:

        @code{.xml}
        <compound kind="struct">
          <name>lib::box</name>
          <templarg>class T</templarg>
        </compound>
        @endcode

        The base classes and template parameters of such an entry are defined
        by the first tagfile that lists them.

        A second tagfile that writes the compound of `lib::box` with another
        parameter finds the flag set when `TagfileIndex::insert` reads it, and
        returns without storing anything, so `lib::box` keeps the `class T`
        of the first tagfile:

        @code{.xml}
        <compound kind="struct">
          <name>lib::box</name>
          <templarg>typename U</templarg>
        </compound>
        @endcode

        The entry takes the flag even when the compound lists no `<templarg>`
        and no `<base>`, so the lists a later tagfile writes cannot replace
        the ones the first that read the compound left out. Without the flag,
        a lookup that follows a base class or reads a template parameter
        would see the lists of whichever tagfile was read last. The entry of
        the namespace `lib` has no such flag.
    */
    compoundRead = 1u << 4,

    /*  The flag of a namespace a tagfile shows to be inline.

        A tagfile does not say that a namespace is inline. It shows it: the
        namespace around it lists the same members, under names that have no
        compound of their own. Here `lib` lists `lib::gadget`, and only
        `lib::v2::gadget` has a compound:

        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <namespace>lib::v2</namespace>
          <class>lib::gadget</class>
        </compound>
        <compound kind="namespace">
          <name>lib::v2</name>
          <class>lib::v2::gadget</class>
        </compound>
        <compound kind="class"><name>lib::v2::gadget</name></compound>
        @endcode

        `TagfileIndex::insert` sets the flag on `lib::v2` once the whole
        tagfile is read, whichever tagfile added the entry, and
        `TagfileIndex::nextTransparent` reads it.

        Without the flag, a lookup of `lib::gadget` would read the members of
        `lib`, find no `gadget` there, and never look in `lib::v2`.
    */
    inlineNamespace = 1u << 5,

    /*  The flag of a scope with an inline namespace or an unscoped enumeration.

        A lookup of the scope `lib` looks through its enumeration `mode`:

        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <member kind="enumeration"><name>mode</name>...</member>
          <member kind="enumvalue"><name>slow</name>...</member>
        </compound>
        @endcode

        `TagfileIndex::insert` sets the flag on `lib` when `mode` joins its
        members, or once it knows that a member is an inline namespace.
        `TagfileIndex::nextTransparent` reads the members of `lib` only when
        `lib` has the flag.

        Without the flag, each lookup in a namespace of ten thousand classes
        would read the ten thousand entries to learn that none is
        transparent.
    */
    hasTransparentMember = 1u << 6
};

/*  Return the union of the flags of `left` and `right`.
*/
constexpr EntryFlags
operator|(EntryFlags const left, EntryFlags const right) noexcept
{
    return static_cast<EntryFlags>(
        static_cast<std::uint16_t>(left) | static_cast<std::uint16_t>(right));
}

/*  Return whether the flags in `set` hold `flag`, or any bit of it.
*/
constexpr bool
has(EntryFlags const set, EntryFlags const flag) noexcept
{
    return (std::to_underlying(set) & std::to_underlying(flag)) != 0;
}

/*  Add the flags of `right` to `left` and return `left`.
*/
constexpr EntryFlags&
operator|=(EntryFlags& left, EntryFlags const right) noexcept
{
    left = left | right;
    return left;
}

/*  One symbol a tagfile documents.

    # Example
    A tagfile with the base URL `https://geom.example/` documents the
    function `geom::polygon::area`:
    @code{.xml}
    <compound kind="class">
      <name>geom::polygon</name>
      <filename>polygon.html</filename>
      <member kind="function">
        <name>area</name>
        <anchorfile>polygon.html</anchorfile><anchor>area</anchor>
        <arglist>() const</arglist>
      </member>
    </compound>
    @endcode

    The member is one entry. `strings` is a `StringPool`, and `polygon` is
    the `EntryIndex` of `geom::polygon`:
    @code{.cpp}
    TagfileEntry area;
    area.name = strings.insert("area");
    area.parent = polygon;
    area.anchorFile = strings.insert("polygon.html");
    area.anchor = strings.insert("area");
    area.kind = SymbolKind::Function;
    assert(area.name == area.anchor); // one string, stored once
    @endcode

    `TagfileIndex::url` joins the base URL, the anchor file and the anchor
    as `https://geom.example/polygon.html#area`.

    An entry knows its name, its scope, where it is documented and what
    kind of symbol it is. What only some entries have is held out of the
    entry: the texts of a record's base classes and of an alias's target
    are in `TagfileIndex::baseTexts_` and `TagfileIndex::targetTexts_`,
    which `TagfileIndex::bases`, `TagfileIndex::aliasTarget` and
    `TagfileIndex::aliasedType` read when a lookup asks for them, and the
    declarator of a function with parameters is in
    `TagfileIndex::functionTexts_`, which a lookup parses only when it
    compares the function. A tagfile that writes a compound as `ns::box<int>`
    gives an entry with the name `box`, the flag of a specialization, and the
    text `int` in `TagfileIndex::specializationArgumentTexts_`.
*/
struct TagfileEntry
{
    // The name, without template arguments: `area` for the member
    // `geom::polygon::area` of the tagfile of a library `geom`
    StringIndex name = StringIndex{};

    // The scope, or `std::nullopt` for the global namespace: the entry of
    // `geom::polygon` for its member `area`, and `std::nullopt` for the
    // entry of the global namespace
    Optional<EntryIndex> parent;

    // The anchor file of the entry, as the tagfile writes it: for the
    // member `area` of `geom::polygon`, `polygon.html`, and for
    // `lib::widget::operator==`, `classlib_1_1widget.html`
    StringIndex anchorFile = StringIndex{};
    // The anchor of the entry on that file, or the position of the empty
    // string: empty for a compound, which has no `<anchor>`, and for the
    // member `perimeter` of `geom::polygon` in a tagfile that writes it
    // with `<anchor />`, and `a8e732de1c002ada707d5510c04bf3d4d` for
    // `lib::widget::operator==`, where `<anchor>` holds that value
    StringIndex anchor = StringIndex{};

    // The kind of symbol the entry documents: `SymbolKind::Function` for
    // the member `area`, `SymbolKind::Namespace` for the scope `lib`,
    // and `SymbolKind::EnumConstant` for the enum value `red` of
    // `lib::widget::color`
    SymbolKind kind = SymbolKind::None;

    // The position in `TagfileIndex::baseUrls_` of the tagfile that gave
    // the anchor file, which `TagfileIndex::url` reads: 0 for the entry of
    // `geom::polygon::area` in the tagfile of `geom`, the
    // first tagfile an index lists, and 1 for an entry of a second
    // tagfile with the base URL `https://b.example/`
    std::uint8_t baseUrlIndex = 0;

    // The `EntryFlags` bits of the entry: `specialization | compoundRead` for
    // the entry a tagfile writes as `lib::box<int>`, and
    // `conversion` for `lib::widget::operator bool`. The namespace `lib` has
    // no flag
    EntryFlags flags = EntryFlags{};

    /*  Return whether the entry has a flag, or any bit of one.
    */
    bool
    has(EntryFlags const flag) const noexcept
    {
        return tagfile::has(flags, flag);
    }
};

// Keep TagfileEntry at 20 bytes (no pointers or wasted padding): memory
// footprint is a primary goal of TagfileIndex, and a large tagfile can
// allocate ten thousand entries.
static_assert(sizeof(TagfileEntry) == 20,
    "TagfileEntry must stay 20 bytes without pointers or padding to keep "
    "TagfileIndex memory footprint small across thousands of entries");

} // mrdocs::detail::tagfile

#endif // MRDOCS_API_DETAIL_CORPUS_TAGFILEENTRY_HPP
