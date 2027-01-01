//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "CorpusProxyAdapter.hpp"
#include <mrdocs/Support/String/String.hpp>
#include <cstdint>
#include <utility>

namespace mrdocs::detail {

namespace {

/*  Return the symbol ID that a script passes as an argument.

    A script can pass a symbol, or only its ID:

        ctx.corpus.has(symbol);
        ctx.corpus.has(symbol.id);

    The result is empty when the argument is missing, or is not an ID, as in
    `ctx.corpus.has("widget")`.
*/
std::optional<SymbolID>
idArgument(dom::Array const& args, std::size_t const index)
{
    MRDOCS_CHECK_OR(index < args.size(), std::nullopt);
    dom::Value const symbolOrId = args.get(index);
    dom::Value const id =
        symbolOrId.isObject() ? symbolOrId.get("id") : symbolOrId;
    MRDOCS_CHECK_OR(id.isString(), std::nullopt);
    return fromBase58Str(id.getString());
}

/*  Add to the corpus the symbol that a script describes in an object.

        ctx.corpus.add({ kind: "function", id: id, name: "draw" });

    `kind` decides the class of the symbol, here `FunctionSymbol`. The other
    keys are its fields, with the names a script reads them by.

    It is an error when the corpus already has a symbol with this ID, or when a
    field cannot have the value of the object. The corpus does not change then.
*/
Expected<void>
insertFromDom(
    Corpus& corpus, dom::Value const& symbolObject, SymbolID const& id)
{
    if (corpus.exists(id))
    {
        return Unexpected(formatError(
            "corpus.add: the corpus already holds the symbol {}",
            toBase58Str(id)));
    }
    Polymorphic<Symbol> symbol = nullOf<Polymorphic<Symbol>>();
    Expected<void> const built =
        described_write::buildPolymorphic<Polymorphic<Symbol>>(
            symbolObject, "symbol",
            [&](Polymorphic<Symbol>&& made) { symbol = std::move(made); });
    if (!built)
    {
        return Unexpected(formatError(
            "corpus.add: the symbol {}: {}",
            toBase58Str(id), built.error().reason()));
    }
    corpus.insert(std::move(symbol));
    return {};
}

} // (anon)

template <corpus_type C>
dom::Value
CorpusProxyAdapter<C>::
symbolCount(Corpus const& corpus) const
{
    return dom::Value(static_cast<std::int64_t>(corpus.size()));
}

template <corpus_type C>
dom::Value
CorpusProxyAdapter<C>::
globalNamespace(Corpus const& corpus) const
{
    return objectOf(corpus.globalNamespace());
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
values(Corpus const&, dom::Array const&) const
{
    // The `next` function of a JavaScript iterator. Once it reaches the
    // end, it stays there, also when the script adds a symbol later
    struct State
    {
        Cursor cursor;
        bool done = false;
    };
    dom::Object iterator;
    iterator.set("next", dom::makeVariadicInvocable(
        [self = *this,
         state = std::make_shared<State>(begin())](
            dom::Array const&) -> dom::Expected<dom::Value>
        {
            self.state()->requireValid(self.name(), "values");
            std::optional<dom::Value> symbol;
            if (!state->done)
            {
                symbol = self.next(state->cursor);
                state->done = !symbol;
            }
            dom::Object result;
            result.set("value", symbol
                ? std::move(*symbol) : dom::Value(dom::Kind::Undefined));
            result.set("done", state->done);
            return dom::Value(std::move(result));
        }));
    return dom::Value(std::move(iterator));
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
getById(Corpus const&, dom::Array const& args) const
{
    // A template calls it with the `id` of a template argument, which is
    // undefined for a symbol that was not extracted. The answer is null,
    // since an error would stop the page
    MRDOCS_CHECK_OR(
        args.size() > 0 && args.get(0).isString(), dom::Value(nullptr));
    std::optional<SymbolID> const id = idArgument(args, 0);
    return id ? symbol(*id) : dom::Value(nullptr);
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
lookup(Corpus const& corpus, dom::Array const& args) const
{
    if (args.size() < 1 || !args.get(0).isString())
    {
        return Unexpected(dom::Error(
            "corpus.lookup: expected a string name"));
    }
    // The second argument is the scope the name is read from
    Expected<Symbol const&> const found = corpus.lookup(
        idArgument(args, 1).value_or(SymbolID::global),
        args.get(0).getString());
    return found ? symbol(found->id) : dom::Value(nullptr);
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
has(Corpus const& corpus, dom::Array const& args) const
{
    std::optional<SymbolID> const id = idArgument(args, 0);
    return dom::Value(id && corpus.exists(*id));
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
forEach(Corpus const&, dom::Array const& args) const
{
    if (args.size() < 1 || !args.get(0).isFunction())
    {
        return Unexpected(dom::Error(
            "corpus.forEach: expected a function"));
    }
    dom::Function const f = args.get(0).getFunction();
    dom::Value const self(toObject());
    Cursor cursor = begin();
    while (std::optional<dom::Value> const each = next(cursor))
    {
        dom::Expected<dom::Value> const called =
            f.call(dom::Array({*each, *each, self}));
        if (!called)
        {
            return Unexpected(called.error());
        }
    }
    return dom::Value(dom::Kind::Undefined);
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
add(Corpus& corpus, dom::Array const& args) const
requires writable
{
    if (args.size() < 1 || !args.get(0).isObject())
    {
        return Unexpected(dom::Error(
            "corpus.add: expected a symbol object"));
    }
    dom::Value const written = args.get(0).get("id");
    if (!written.isString())
    {
        return Unexpected(dom::Error("corpus.add: the symbol has no id"));
    }
    std::optional<SymbolID> const id = idArgument(args, 0);
    if (!id || !*id)
    {
        return Unexpected(dom::Error(std::format(
            "corpus.add: '{}' is not a symbol id",
            written.getString().get())));
    }
    Expected<void> const added = insertFromDom(corpus, args.get(0), *id);
    if (!added)
    {
        return Unexpected(dom::Error(added.error().reason()));
    }
    shared_->changes.order.append(*corpus.get(*id));
    return dom::Value(toObject());
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
remove(Corpus& corpus, dom::Array const& args) const
requires writable
{
    std::optional<SymbolID> const id = idArgument(args, 0);
    MRDOCS_CHECK_OR(id, dom::Value(false));
    Polymorphic<Symbol> symbol = corpus.extract(*id);
    MRDOCS_CHECK_OR(!symbol.valueless_after_move(), dom::Value(false));
    shared_->changes.entries.erase(*symbol);
    shared_->changes.order.erase(std::move(symbol));
    return dom::Value(true);
}

template <corpus_type C>
dom::Expected<dom::Value>
CorpusProxyAdapter<C>::
clear(Corpus& corpus, dom::Array const&) const
requires writable
{
    shared_->changes.order.clear();
    corpus.clear();
    shared_->changes.entries.update(corpus);
    return dom::Value(dom::Kind::Undefined);
}

template <corpus_type C>
constexpr typename CorpusProxyAdapter<C>::ValueMember
CorpusProxyAdapter<C>::
valueMembers[2] = {
    {"size", &CorpusProxyAdapter::symbolCount},
    {"globalNamespace", &CorpusProxyAdapter::globalNamespace}};

template <corpus_type C>
constexpr ProxyMember<CorpusProxyAdapter<C>, Corpus const>
CorpusProxyAdapter<C>::
constMembers[5] = {
    {"values", &CorpusProxyAdapter::values},
    {"get", &CorpusProxyAdapter::getById},
    {"lookup", &CorpusProxyAdapter::lookup},
    {"has", &CorpusProxyAdapter::has},
    {"forEach", &CorpusProxyAdapter::forEach}};

template <corpus_type C>
constexpr std::array<
    ProxyMember<CorpusProxyAdapter<C>, Corpus>,
    CorpusProxyAdapter<C>::writable ? 3 : 0>
CorpusProxyAdapter<C>::
mutableMembers = []
{
    if constexpr (writable)
    {
        return std::array<ProxyMember<CorpusProxyAdapter, Corpus>, 3>{{
            {"add", &CorpusProxyAdapter::add},
            {"delete", &CorpusProxyAdapter::remove},
            {"clear", &CorpusProxyAdapter::clear}}};
    }
    else
    {
        return std::array<ProxyMember<CorpusProxyAdapter, Corpus>, 0>{};
    }
}();

template class CorpusProxyAdapter<Corpus>;
template class CorpusProxyAdapter<Corpus const>;

} // mrdocs::detail
