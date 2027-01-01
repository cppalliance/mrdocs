//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_CORPUSPROXYADAPTER_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_CORPUSPROXYADAPTER_HPP

#include "../../../Support/Proxy.hpp"
#include "../../../Support/Proxy/ObjectProxy.hpp"
#include "../../../Support/Proxy/ProxyMember.hpp"
#include "ChildAccessor.hpp"
#include "SymbolAccessor.hpp"
#include "SymbolEntries.hpp"
#include "SymbolOrder.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/DescribedToDom.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

namespace mrdocs::detail {

/*  Satisfied for `Corpus`, which a script can change, and for `Corpus const`.
*/
template <class C>
concept corpus_type = std::same_as<std::remove_const_t<C>, Corpus>;

/*  The adapter of a corpus, whose object works like a `Set` of JavaScript.

    `tag_invoke` of a corpus documents its keys. `ObjectProxy` checks the state
    before each use.

    The target is fixed: it is always the same corpus. The object of a symbol
    has a dynamic target, which it finds in the corpus each time.

    # Copies
    A script can keep a function and drop the object:

        find = ctx.corpus.lookup;               // in a transform
        find("lib::draw");                      // in the next transform
        find("lib::draw");                      // in a generator: an error

    `find` holds a copy of this adapter, which is a pointer to the corpus and
    two shared pointers. The first one is the state, and it is there to give the
    error once the corpus of the callbacks is gone. The other one is a `Shared`,
    with the data that is not in the corpus. All the copies have the same one,
    so a key that a script adds to `ctx.corpus` is also in the object that
    `ctx.corpus.add(symbol)` returns.

    # Order of the symbols
    A `Set` visits its values in the order they were added, and a loop goes on
    while the script adds and deletes values. The symbols of a `Corpus` have
    no such order: they are in a hash table, and a change can invalidate its
    iterators. A writable object keeps the order in a `SymbolOrder`. For
    example, a script deletes `lib::square` and then adds `lib::circle`:

        vector:   lib  lib::square  lib::circle
        deleted:  lib::square

    @li A loop reads the vector from left to right and skips the deleted
    symbols. A loop at `lib::square` when it goes away still finds
    `lib::circle`.
    @li `add` puts the symbol at the end of the vector, so a loop that is
    running gets to it.
    @li `updateIndices` makes the vector again, once no loop is running.

    A read-only object has no `SymbolOrder`. Its corpus does not change, so
    `Corpus::iterator` is enough for the loops.
*/
template <corpus_type C>
class CorpusProxyAdapter
{
    // How far a loop went
    using Cursor = std::conditional_t<
        std::is_const_v<C>, Corpus::iterator, SymbolOrder::Cursor>;

    // What a script changed that the corpus does not hold
    struct Changes
    {
        SymbolOrder order;
        SymbolEntries entries;
    };

    // What the copies of an object have in common
    struct Shared
    {
        std::shared_ptr<ProxyState> state;

        // The keys that a script or a generator added, such as `getUrl`
        dom::Object added;

        MRDOCS_NO_UNIQUE_ADDRESS std::conditional_t<
            std::is_const_v<C>, std::monostate, Changes> changes;
    };

    // A key that a script reads as a value, and the function that makes it
    struct ValueMember
    {
        std::string_view name;
        dom::Value (CorpusProxyAdapter::*value)(Corpus const&) const;
    };

    static constexpr bool writable = !std::is_const_v<C>;

    C* corpus_;
    std::shared_ptr<ProxyState const> state_;
    std::shared_ptr<Shared> shared_;

    // The values of the object: `size` and `globalNamespace`
    static ValueMember const valueMembers[2];

public:
    // The functions of the object. A script can call the ones in the second
    // list when it can change the corpus
    static ProxyMember<CorpusProxyAdapter, Corpus const> const constMembers[5];
    static std::array<
        ProxyMember<CorpusProxyAdapter, Corpus>, writable ? 3 : 0> const
        mutableMembers;

    CorpusProxyAdapter(C& corpus, std::shared_ptr<ProxyState> const& state)
        : corpus_(&corpus)
        , state_(state)
        , shared_(makeShared(corpus, state))
    {
    }

    // Take the order of the loops from the corpus again
    void
    updateIndices() const
    requires writable
    {
        shared_->changes.order.update(*corpus_);
        shared_->changes.entries.update(*corpus_);
    }

    // Make every later use an error, and drop all the copies hold. A key that
    // a script added can hold this object, and the two would never go away
    void
    invalidate() const
    {
        shared_->state->invalidate();
        std::exchange(shared_->added, dom::Object());
        if constexpr (writable)
        {
            shared_->changes.order.clear();
            shared_->changes.entries.clear();
        }
    }

    std::string_view
    name() const
    {
        return "corpus";
    }

    C*
    object() const
    {
        return corpus_;
    }

    std::shared_ptr<ProxyState const> const&
    state() const
    {
        return state_;
    }

    // Return the value of a key that is not a function. For a key such as `add`
    // it returns nothing, and `ObjectProxy` finds the function in `constMembers`
    // or `mutableMembers`. An added key never hides one of these, since `set`
    // refuses their names
    dom::Value
    get(Corpus const& corpus, std::string_view const key) const
    {
        for (ValueMember const& member : valueMembers)
        {
            if (key == member.name)
            {
                return (this->*member.value)(corpus);
            }
        }
        return shared_->added.get(key);
    }

    // Add a key to the object, which does not change the corpus. The names of
    // the three lists, and `equals`, which every proxy has, are an error
    void
    set(dom::String key, dom::Value newValue) const
    {
        if (isCorpusKey(key.get()) || key.get() == ProxyEquals::name)
        {
            throw std::runtime_error(std::format(
                "corpus.{} is read-only", key.get()));
        }
        shared_->added.set(std::move(key), std::move(newValue));
    }

    bool
    exists(Corpus const&, std::string_view const key) const
    {
        return isCorpusKey(key) || shared_->added.exists(key);
    }

    std::size_t
    size(Corpus const&) const
    {
        std::size_t count = shared_->added.size();
        visitCorpusKeys([&](std::string_view) { ++count; return true; });
        return count;
    }

    bool
    visit(
        Corpus const&,
        std::function<bool(dom::String, dom::Value)> const& f) const
    {
        // The object also makes the values of the keys that are functions
        dom::Object const object = toObject();
        return visitCorpusKeys([&](std::string_view const key)
            {
                return f(dom::String(key), object.get(key));
            }) && shared_->added.visit(f);
    }

private:
    // Return an object that shares everything with this one
    dom::Object
    toObject() const
    {
        return dom::newObject<ObjectProxy<CorpusProxyAdapter>>(*this);
    }

    static std::shared_ptr<Shared>
    makeShared(C& corpus, std::shared_ptr<ProxyState> const& state)
    {
        if constexpr (writable)
        {
            return std::make_shared<Shared>(
                state, dom::Object(), Changes{SymbolOrder(corpus), {}});
        }
        else
        {
            return std::make_shared<Shared>(state, dom::Object());
        }
    }

    // Call `f` with each key that a script cannot write, until it returns false
    template <std::predicate<std::string_view> F>
    static bool
    visitCorpusKeys(F const& f)
    {
        auto const nameOf = [](auto const& member) { return member.name; };
        bool const more =
            std::ranges::all_of(valueMembers, f, nameOf) &&
            std::ranges::all_of(constMembers, f, nameOf);
        if constexpr (writable)
        {
            return more && std::ranges::all_of(mutableMembers, f, nameOf);
        }
        else
        {
            return more;
        }
    }

    static bool
    isCorpusKey(std::string_view const key)
    {
        return !visitCorpusKeys(
            [&](std::string_view const other) { return key != other; });
    }

    // Return the cursor of a loop that has visited nothing
    Cursor
    begin() const
    {
        if constexpr (writable)
        {
            return {};
        }
        else
        {
            return corpus_->begin();
        }
    }

    // Return the object of the next symbol of a loop, or nothing at the end
    std::optional<dom::Value>
    next(Cursor& cursor) const
    {
        if constexpr (writable)
        {
            Optional<Symbol const&> const found =
                shared_->changes.order.next(cursor);
            MRDOCS_CHECK_OR(found, std::nullopt);
            return objectOf(*found);
        }
        else
        {
            MRDOCS_CHECK_OR(cursor != corpus_->end(), std::nullopt);
            return objectOf(*cursor++);
        }
    }

    // Return the object of a symbol, or null when the corpus does not hold it
    dom::Value
    symbol(SymbolID const& id) const
    {
        Optional<Symbol const&> const found = corpus_->get(id);
        return found ? objectOf(*found) : dom::Value(nullptr);
    }

    // Return an object of a symbol, whose writes call `Corpus::modify`
    dom::Value
    objectOf(Symbol const& symbol) const
    {
        if constexpr (writable)
        {
            return mrdocs::visit(symbol,
                [&]<final_class_of<Symbol> S>(S const& found)
                {
                    return writableSymbol(found);
                });
        }
        else
        {
            return describedToDom(symbol, state_);
        }
    }

    template <final_class_of<Symbol> S>
    dom::Value
    writableSymbol(S const& symbol) const
    requires writable
    {
        return accessorToDom(
            DynamicAccessor<S>(SymbolAccessor<S>(
                *corpus_, shared_->changes.entries.get(symbol))),
            state_);
    }

    // ctx.corpus.size: the number of symbols
    dom::Value
    symbolCount(Corpus const& corpus) const;

    // ctx.corpus.globalNamespace: the object of the global namespace
    dom::Value
    globalNamespace(Corpus const& corpus) const;

    // for (const symbol of ctx.corpus): return the iterator of the loop
    dom::Expected<dom::Value>
    values(Corpus const&, dom::Array const&) const;

    // ctx.corpus.get(id): return the symbol with this ID, or null
    dom::Expected<dom::Value>
    getById(Corpus const&, dom::Array const& args) const;

    // ctx.corpus.lookup("lib::draw"): return the symbol with this name, or
    // null. A second argument is the scope to search from: lookup("draw", lib)
    dom::Expected<dom::Value>
    lookup(Corpus const& corpus, dom::Array const& args) const;

    // ctx.corpus.has(symbol): return whether the corpus has the symbol
    dom::Expected<dom::Value>
    has(Corpus const& corpus, dom::Array const& args) const;

    // ctx.corpus.forEach(f): call f(symbol, symbol, corpus) for each symbol, as
    // the forEach of a JavaScript Set does
    dom::Expected<dom::Value>
    forEach(Corpus const&, dom::Array const& args) const;

    // ctx.corpus.add({ kind: "function", id: id, name: "draw" }): add a symbol,
    // and return the corpus
    dom::Expected<dom::Value>
    add(Corpus& corpus, dom::Array const& args) const
    requires writable;

    // ctx.corpus.delete(symbol): remove the symbol, and return whether the
    // corpus had it. C++ does not allow the name `delete`
    dom::Expected<dom::Value>
    remove(Corpus& corpus, dom::Array const& args) const
    requires writable;

    // ctx.corpus.clear(): remove every symbol. The global namespace stays, with
    // no members and no doc
    dom::Expected<dom::Value>
    clear(Corpus& corpus, dom::Array const&) const
    requires writable;
};

static_assert(object_proxy_adapter<CorpusProxyAdapter<Corpus>>);
static_assert(object_proxy_adapter<CorpusProxyAdapter<Corpus const>>);

extern template class CorpusProxyAdapter<Corpus>;
extern template class CorpusProxyAdapter<Corpus const>;

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_CORPUSPROXYADAPTER_HPP
