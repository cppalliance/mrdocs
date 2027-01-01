//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_SYMBOL_HPP
#define MRDOCS_API_METADATA_SYMBOL_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata/Symbol/SymbolBase.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <compare>
#include <string>

namespace mrdocs {

class Config;
class Corpus;

// The classes derived from Symbol. Each one derives from it, so
// `SymbolBase.hpp` declares the base alone, and this list is what lets
// `visit` and the comparisons reach a derived class through a reference to
// Symbol.
#define INFO(X) MRDOCS_DERIVED_ENTRY(Symbol, X##Symbol)
MRDOCS_DESCRIBE_DERIVED_BEGIN(Symbol)
#include <mrdocs/Metadata/Symbol/SymbolNodes.inc>
MRDOCS_DESCRIBE_DERIVED_END(Symbol)

/** Merges two Symbol objects according to the behavior of the derived class.

    @param I The Symbol object to merge into.
    @param Other The Symbol object to merge from.
*/
template <polymorphic_storage_for<Symbol> SymbolTy>
void
merge(SymbolTy& I, SymbolTy&& Other)
{
    MRDOCS_ASSERT(I.Kind == Other.Kind);
    MRDOCS_ASSERT(I.id == Other.id);
    Symbol& base = I;
    visit(base, [&]<typename DerivedSymbolTy>(DerivedSymbolTy& derived) mutable
    {
        auto& otherDerived = static_cast<DerivedSymbolTy&>(Other);
        merge(derived, std::move(otherDerived));
    });
}

/** A concept for types that have `Symbol` members.

    In most cases `T` is another `Symbol` type that
    has a `Members` member which is a range of
    `SymbolID` values.
*/
template <class SymbolTy>
concept SymbolParent = requires(SymbolTy const& I)
{
    { allMembers(I) } -> range_of<SymbolID>;
};

/** Return the name of a symbol with its template arguments.

    # Example
    @code{.cpp}
    template <class T = void> struct box {};
    template <> struct box<int> {};
    template <> struct box<> {};
    template <class... T> struct list {};
    template <> struct list<> {};
    @endcode

    The names of the specializations are `box<int>`, `box<>` and `list<>`.
    The names of the primary templates are `box` and `list`.

    @param symbol The symbol.
    @return The name, which is not qualified.
*/
MRDOCS_DECL
std::string
nameWithTemplateArguments(Symbol const& symbol);

/** Order two symbols the way a list of members shows them.

    `f(int)` goes before `f(int, int)` even when it is declared after it.
    The `<=>` of a symbol can't give this order: it reads the anchor and the
    source location before the parameters.

    The `Kind` decides first. For symbols that can be templates, the first of
    these that differs decides:

    @li the name,
    @li for guides, the deduced type,
    @li for functions and guides, the number of parameters,
    @li whether the symbol is a template or a specialization, then the
        number of template arguments and of template parameters,
    @li for functions and guides, the parameters,
    @li the template arguments, then the template parameters,
    @li the members of `Symbol`, with @ref compareMembers.

    Two symbols of any other kind are ordered by their `<=>`.

    @param a The first symbol.
    @param b The second symbol.
    @return `equal` only for symbols with one ID.
*/
MRDOCS_DECL
std::strong_ordering
compareForListing(Symbol const& a, Symbol const& b);

/** Order two symbols the way a list of members shows them, with the sort options.

    With `sort-members-ctors-1st: true`, the constructor of `widget` goes
    before its member `alpha()`, although `alpha` is the first by name.

    The options decide in this order, and a tie goes to the next one:

    @li The groups: constructors, destructors and assignments first, then
    relational operators and conversions last.
    @li `sort-members-by` for the members of a record, or
    `sort-namespace-members-by` for any other: the name or the location.
    When the two options differ, a list with both kinds, such as the classes
    derived from a class, has the members of the records last.
    @li The order of the overload without options.

    @param a The first symbol.
    @param b The second symbol.
    @param config The configuration with the sort options.
    @param corpus The corpus with the parent of the symbols.
    @return `equal` only for symbols with one ID.
*/
MRDOCS_DECL
std::strong_ordering
compareForListing(
    Symbol const& a,
    Symbol const& b,
    Config const& config,
    Corpus const& corpus);

/** Convert a symbol to its DOM object, with the members of its derived class.

    The object is a read-only view of the symbol, which must outlive it.
    References to other symbols are their base58 IDs.

    # Example
    @code{.cpp}
    Symbol const& circle = corpus.lookup("lib::circle").value();
    dom::Value const object = dom::valueFrom(circle);
    assert(object.get("kind").getString() == "record");
    @endcode

    @param symbolObject The value that receives the object.
    @param symbol The symbol to view.
*/
MRDOCS_DECL
void
tag_invoke(dom::ValueFromTag, dom::Value& symbolObject, Symbol const& symbol);

} // mrdocs

#endif // MRDOCS_API_METADATA_SYMBOL_HPP
