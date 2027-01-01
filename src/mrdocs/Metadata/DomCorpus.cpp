//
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

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Metadata/DocComment.hpp>
#include <mrdocs/Metadata/DomCorpus.hpp>
#include <mrdocs/Support/DescribedToDom.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <cstddef>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>


namespace mrdocs {

namespace {

// Visit a symbol's polymorphic kind and wrap the concrete derived type
// in a templated DescribedObjectProxy, returned as a DOM value. This is
// the single entry point through which both the generator (`@root.mrdocs
// .corpus`) and extension scripts (`ctx.corpus`) obtain a symbol object;
// every other proxy comes from a nested read. `SymbolT` carries the
// symbol's constness, so a const symbol yields a read-only proxy.
template <class SymbolT>
dom::Value
makeSymbolProxyValue(SymbolT& sym)
{
    dom::Value result;
    visit(sym, [&](auto& concrete)
    {
        using Concrete = std::remove_reference_t<decltype(concrete)>;
        result = dom::Value(
            dom::newObject<DescribedObjectProxy<Concrete>>(concrete));
    });
    return result;
}

// Return the corpus of a read-only corpus object.
Corpus const&
corpusOf(Corpus const* corpus)
{
    return *corpus;
}

// Return the corpus of a corpus object that a script may change.
Corpus const&
corpusOf(std::shared_ptr<CorpusDrafts> const& drafts)
{
    return drafts->corpus();
}

// Return a symbol as const for a read-only corpus object, or null.
Symbol const*
symbolOf(Corpus const* corpus, SymbolID const& id)
{
    Optional<Symbol const&> const symbol = corpus->get(id);
    return symbol ? &*symbol : nullptr;
}

// Return the copy of a symbol that a script may change, or null.
Symbol*
symbolOf(std::shared_ptr<CorpusDrafts> const& drafts, SymbolID const& id)
{
    return drafts->find(id);
}

// A lazy array view over every symbol in a corpus. It captures only the
// ids up front and materializes a symbol proxy on demand when an element
// is read, so exposing the whole corpus costs nothing until a symbol is
// actually visited. `Source` is a corpus for read-only symbols, or the
// drafts of one for symbols a script may change.
template <class Source>
class CorpusSymbolsArray final : public dom::ArrayImpl
{
    Source source_;
    std::vector<SymbolID> ids_;

public:
    explicit CorpusSymbolsArray(Source source)
        : source_(std::move(source))
    {
        for (Symbol const& sym : corpusOf(source_))
        {
            ids_.push_back(sym.id);
        }
    }

    std::size_t size() const override { return ids_.size(); }

    dom::Value get(std::size_t i) const override
    {
        if (i >= ids_.size())
        {
            return dom::Value(dom::Kind::Undefined);
        }
        auto* sym = symbolOf(source_, ids_[i]);
        if (!sym)
        {
            return dom::Value(nullptr);
        }
        return makeSymbolProxyValue(*sym);
    }
};

template <class Source>
dom::Value
buildCorpusDomImpl(Source const& source)
{
    dom::Object corpusObj;

    // `corpus.symbols`: every symbol, materialized lazily on access.
    corpusObj.set("symbols",
        dom::newArray<CorpusSymbolsArray<Source>>(source));

    // `corpus.globalNamespace`: the root of the symbols, which is not one of
    // them.
    corpusObj.set("globalNamespace",
        makeSymbolProxyValue(*symbolOf(source, SymbolID::global)));

    // `corpus.get id`: decode a base58 id string and return that
    // symbol's proxy, or null when the id is malformed or absent.
    corpusObj.set("get", dom::makeVariadicInvocable(
        [source]
        (dom::Array const& args) -> dom::Expected<dom::Value>
        {
            // A missing or non-string argument is an absent id, so return
            // null rather than erroring. Templates call `corpus.get x` on
            // fields like a template argument's `id`, which is legitimately
            // undefined when the referenced symbol was not extracted (for
            // example a dependency). Erroring there would abort rendering the
            // whole page instead of just omitting a link.
            if (args.size() < 1 || !args.get(0).isString())
            {
                return dom::Value(nullptr);
            }
            auto const id = fromBase58Str(args.get(0).getString());
            if (!id)
            {
                return dom::Value(nullptr);
            }
            auto* sym = symbolOf(source, *id);
            if (!sym)
            {
                return dom::Value(nullptr);
            }
            return makeSymbolProxyValue(*sym);
        }));

    // `corpus.lookup name`: look up a symbol by qualified name from the
    // global namespace, or null.
    //
    // `corpus.lookup name context`: resolve `name` relative to a scope
    // instead: `context` is either a symbol object (its `id` is used) or a
    // base58 id string. This lets a template resolve a name the way the
    // symbol being rendered would see it, e.g. an unqualified name that
    // names a sibling.
    corpusObj.set("lookup", dom::makeVariadicInvocable(
        [source]
        (dom::Array const& args) -> dom::Expected<dom::Value>
        {
            if (args.size() < 1 || !args.get(0).isString())
            {
                return Unexpected(dom::Error(
                    "corpus.lookup: expected a string name"));
            }

            // Resolve the optional context argument to a scope id.
            SymbolID context = SymbolID::global;
            if (args.size() >= 2)
            {
                dom::Value const ctx = args.get(1);
                dom::Value const ctxId =
                    ctx.isObject() ? ctx.get("id") : ctx;
                if (ctxId.isString())
                {
                    if (auto const id = fromBase58Str(ctxId.getString()))
                    {
                        context = *id;
                    }
                }
            }

            Expected<Symbol const&> const result =
                corpusOf(source).lookup(context, args.get(0).getString());
            if (!result)
            {
                return dom::Value(nullptr);
            }
            auto* sym = symbolOf(source, result.value().id);
            if (!sym)
            {
                return dom::Value(nullptr);
            }
            return makeSymbolProxyValue(*sym);
        }));

    return {std::move(corpusObj)};
}

} // (anon)

struct CorpusDrafts::Impl
{
    // The corpus that `commit` changes.
    Corpus& corpus;

    // The copy of each symbol, keyed by the ID the symbol has in the corpus.
    std::unordered_map<SymbolID, Polymorphic<Symbol>> drafts;

    // The keys of `drafts` in the order `find` made the copies, so `commit`
    // stores them in the same order on every run.
    std::vector<SymbolID> order;

    // Whether `commit` ran.
    bool committed = false;
};

CorpusDrafts::
CorpusDrafts(Corpus& corpus)
    : impl_(std::make_unique<Impl>(Impl{corpus, {}, {}, false}))
{
}

CorpusDrafts::
~CorpusDrafts() = default;

Corpus const&
CorpusDrafts::
corpus() const noexcept
{
    return impl_->corpus;
}

Symbol*
CorpusDrafts::
find(SymbolID const& id)
{
    MRDOCS_CHECK_OR(!impl_->committed, nullptr);
    if (auto const it = impl_->drafts.find(id); it != impl_->drafts.end())
    {
        return &*it->second;
    }
    Optional<Symbol const&> const held = impl_->corpus.get(id);
    MRDOCS_CHECK_OR(held, nullptr);
    Polymorphic<Symbol> draft = visit(*held, []<class T>(T const& symbol) {
        return Polymorphic<Symbol>(std::in_place_type<T>, symbol);
    });
    Symbol& result = *draft;
    impl_->drafts.try_emplace(id, std::move(draft));
    impl_->order.push_back(id);
    return &result;
}

void
CorpusDrafts::
commit()
{
    MRDOCS_CHECK_OR(!impl_->committed);
    impl_->committed = true;
    for (SymbolID const& id : impl_->order)
    {
        visit(*impl_->drafts.at(id), [&]<class T>(T const& draft) {
            Optional<T const&> const held = impl_->corpus.get<T>(id);
            MRDOCS_CHECK_OR(held && *held != draft);
            impl_->corpus.modify<T>(id, [&](T& symbol) { symbol = draft; });
        });
    }
}

dom::Value
buildCorpusDom(std::shared_ptr<CorpusDrafts> const& drafts)
{
    return buildCorpusDomImpl(drafts);
}

dom::Value
buildCorpusDom(Corpus const& corpus)
{
    return buildCorpusDomImpl(&corpus);
}

dom::Value
buildSymbolDom(Symbol const& sym)
{
    return makeSymbolProxyValue(sym);
}

DomCorpus::
~DomCorpus() = default;

DomCorpus::
DomCorpus(Corpus const& corpus)
    : corpus_(corpus)
{
}

Corpus const&
DomCorpus::
getCorpus() const
{
    return corpus_;
}


dom::Object
DomCorpus::
construct(Symbol const& I) const
{
    // See the declaration for what this view is. `visit` downcasts to
    // the concrete symbol type; `dom::valueFrom` then produces the
    // reflection view for it (see the valueFrom tag_invoke in
    // DescribedToDom.hpp). `U` is const, so the view is read-only.
    return visit(I, []<class T>(T const& U) -> dom::Object
        { return dom::valueFrom(U).getObject(); });
}

dom::Value
DomCorpus::
get(SymbolID const& id) const
{
    if (!id)
    {
        return nullptr;
    }
    // VFALCO Hack to deal with symbol IDs
    // being emitted without the corresponding data.
    Optional<Symbol const&> const I = corpus_.get(id);
    MRDOCS_CHECK_OR(I, {});
    return construct(*I);
}

} // mrdocs
