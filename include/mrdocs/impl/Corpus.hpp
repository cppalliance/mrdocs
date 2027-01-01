//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_IMPL_CORPUS_HPP
#define MRDOCS_API_IMPL_CORPUS_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Support/ScopeExit.hpp>
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace mrdocs {

/** The iterator over the symbols of a corpus.

    @ref Corpus::insert, @ref Corpus::extract and @ref Corpus::modify may
    invalidate it, so collect the IDs first, then change the symbols:

    @code{.cpp}
    std::vector<SymbolID> ids;
    for (Symbol const& symbol : corpus)
    {
        ids.push_back(symbol.id);
    }
    for (SymbolID const& id : ids)
    {
        corpus.modify(id, document);
    }
    @endcode
*/
class Corpus::iterator
{
    Corpus const* corpus_ = nullptr;
    Symbol const* val_ = nullptr;

public:
    /** Value type yielded by the iterator.
    */
    using value_type = const Symbol;
    /** Unsigned size type.
    */
    using size_type = std::size_t;
    /** Signed difference type.
    */
    using difference_type = std::ptrdiff_t;
    /** Pointer to value.
    */
    using pointer = value_type*;
    /** Reference to value.
    */
    using reference = value_type&;
    /** Pointer to const value.
    */
    using const_pointer = value_type const*;
    /** Reference to const value.
    */
    using const_reference = value_type const&;

    /** Default constructor.
    */
    iterator() = default;
    /** Copy constructor.
    */
    iterator(iterator const&) = default;
    /** Copy assignment.
    */
    iterator& operator=(iterator const&) = default;

    /** Construct an iterator from corpus storage pointers.
        @param corpus The parent corpus.
        @param val The current symbol.
    */
    iterator(Corpus const* corpus, Symbol const* val)
        : corpus_(corpus)
        , val_(val)
    {
    }

    /** Pre-increment.

        @return *this advanced to next element.
    */
    iterator& operator++()
    {
        MRDOCS_ASSERT(val_);
        val_ = next();
        return *this;
    }

    /** Post-increment.

        @param dummy Unused postfix increment discriminator.
        @return Iterator prior to increment.
    */
    iterator operator++(int dummy)
    {
        (void)dummy;
        auto temp = *this;
        MRDOCS_ASSERT(val_);
        val_ = next();
        return temp;
    }

    /** Pointer-like access to the current symbol.
        @return Pointer to the current Symbol.
    */
    const_pointer operator->() const noexcept
    {
        MRDOCS_ASSERT(val_);
        return val_;
    }

    /** Dereference to the current symbol.
        @return Reference to the current Symbol.
    */
    const_reference operator*() const noexcept
    {
        MRDOCS_ASSERT(val_);
        return *val_;
    }

    /** Equality comparison.
    */
    bool operator==(iterator const& other) const noexcept
    {
        return val_ == other.val_;
    }

    /** Inequality comparison.
    */
    bool operator!=(iterator const& other) const noexcept
    {
        return val_ != other.val_;
    }

private:
    // Return the symbol after the current one, or null at the end. The first
    // symbol of the loops comes after the global namespace
    MRDOCS_DECL
    Symbol const*
    next() const noexcept;
};

template <Corpus::VisitMembersOptions Opts, SymbolParent T, class F, class... Args>
void
Corpus::
visitMembers(T const& I, F&& f, Args&&... args) const
{
    auto const isOwn = [this, &I](SymbolID const& id)
    {
        Optional<Symbol const&> const member = get(id);
        return member && member->Parent == I.id;
    };
    auto members = [&]
    {
        if constexpr (Opts.skipInherited)
        {
            return allMembers(I) | std::views::filter(isOwn);
        }
        else
        {
            return std::views::all(allMembers(I));
        }
    }();
    visitIDs(members, std::forward<F>(f), std::forward<Args>(args)...);
}

template <std::derived_from<Symbol> T, class F>
bool
Corpus::
modify(SymbolID const& id, F&& f)
{
    Optional<Symbol const&> const found = get(id);
    MRDOCS_CHECK_OR(found, false);
    if constexpr (!std::same_as<T, Symbol>)
    {
        MRDOCS_CHECK_OR(found->Kind == T::kind_id, false);
    }
    // A copy, since `id` may be a member of the symbol `f` changes
    SymbolID const original = id;
    auto const change = [&f](Symbol& symbol)
    {
        if constexpr (!std::same_as<T, Symbol>)
        {
            std::invoke(f, static_cast<T&>(symbol));
        }
        else if constexpr (std::invocable<F&, Symbol&>)
        {
            std::invoke(f, symbol);
        }
        else
        {
            visit(symbol, f);
        }
    };
    if (original == SymbolID::global)
    {
        return modifyGlobalNamespace(change);
    }
    Polymorphic<Symbol> held = extract(original);
    // The ID `f` gives the symbol is taken when free; otherwise the
    // symbol goes back under its old ID
    bool kept = true;
    {
        ScopeExit const putBack([&]
        {
            if (insert(std::move(held)))
            {
                return;
            }
            kept = false;
            held->id = original;
            insert(std::move(held));
        });
        change(*held);
    }
    return kept;
}

template <range_of<SymbolID> R>
auto
Corpus::
find(R&& range) const
{
    return
        std::views::transform(
            range,
            [this](SymbolID const& id) -> Symbol const*
            {
                Optional<Symbol const&> const symbol = get(id);
                return symbol ? std::addressof(*symbol) : nullptr;
            }) |
        std::views::filter([](Symbol const* info)
            {
                return info != nullptr;
            }) |
        std::views::transform([](Symbol const* info) -> Symbol const&
            {
                return *info;
            }) |
        std::views::common;
}

} // mrdocs

#endif // MRDOCS_API_IMPL_CORPUS_HPP
