//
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

#ifndef MRDOCS_API_METADATA_DOMCORPUS_HPP
#define MRDOCS_API_METADATA_DOMCORPUS_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Dom.hpp>
#include <memory>

namespace mrdocs {

class Corpus;
struct Symbol;
struct DocComment;
class SymbolID;

/** Front-end factory for producing Dom nodes.

    This class keeps a reference to the @ref Corpus
    of extracted metadata, and provides a mechanism
    for constructing DOM nodes representing the metadata.

    A @ref Generator can subclass this object
    then uses it to create the Dom nodes used
    as input for rendering template engines.
*/
class MRDOCS_DECL
    DomCorpus
{
    Corpus const& corpus_;

public:
    /** Destructor.
    */
    virtual ~DomCorpus();

    /** Constructor.

        Ownership of the specified Corpus is not
        transferred; the caller is responsible for
        ensuring the lifetime extension of the object.

        @param corpus The Corpus whose metadata to use.
    */
    DomCorpus(Corpus const& corpus);

    /** Returns the Corpus associated with the Dom.
    */
    Corpus const& getCorpus() const;

    /** Returns the Corpus associated with the Dom.
    */
    Corpus const& operator*() const
    {
        return getCorpus();
    }

    /** Returns the Corpus associated with the Dom.
    */
    Corpus const* operator->() const
    {
        return &getCorpus();
    }

    /** Construct the Dom object representing the specified symbol.

        The object is a pure reflection view of the concrete C++ symbol:
        its fields come from `describe`, cross-references stay as their
        reflected SymbolID strings (a template resolves them explicitly,
        e.g. via a `lookup_symbol` helper), and there are no computed
        "exception" fields. The view is read-only.

        Called internally when a symbol's `dom::Object` is needed and was
        not found in the cache.
    */
    virtual
    dom::Object
    construct(Symbol const& I) const;

    /** Return a Dom object representing the given symbol.

        @return A value containing the symbol
        contents, or null if `id` is invalid.

        @param id The id of the symbol to return.
    */
    dom::Value
    get(SymbolID const& id) const;
};

/** Copies of the symbols that a transform script changes.

    The corpus gives its symbols as const, so a script writes to copies
    of them. The first `find` of a symbol copies it, and later calls
    return the same copy. `commit` stores the copies that differ from
    their symbols.

    A copy lives as long as this object. A script that keeps one after
    `commit` changes the copy, and never the corpus.

    @code{.cpp}
    std::shared_ptr<CorpusDrafts> const drafts =
        std::make_shared<CorpusDrafts>(corpus);
    script(buildCorpusDom(drafts));
    drafts->commit();
    @endcode
*/
class MRDOCS_DECL
    CorpusDrafts
{
    struct Impl;

    // Kept apart because low-level headers of the metadata, where the
    // symbols are incomplete types, include this one.
    std::unique_ptr<Impl> impl_;

public:
    /** Construct the drafts of a corpus, with no copy yet.

        @param corpus The corpus. It must outlive the drafts.
    */
    explicit
    CorpusDrafts(Corpus& corpus);

    CorpusDrafts(CorpusDrafts const&) = delete;

    /// Destroy the copies. The ones not committed are lost.
    ~CorpusDrafts();

    CorpusDrafts& operator=(CorpusDrafts const&) = delete;

    /// Return the corpus the copies come from.
    Corpus const&
    corpus() const noexcept;

    /** Return the copy of a symbol.

        @param id The ID of the symbol.
        @return The copy, or null when the corpus holds no symbol with
        the ID or the drafts were committed.
    */
    Symbol*
    find(SymbolID const& id);

    /** Store the copies that differ from their symbols in the corpus.

        A copy to which the script gave the ID of another symbol isn't
        stored. A second call does nothing.
    */
    void
    commit();
};

/** Build a DOM object representing an entire corpus, which a script may change.

    The object has the shape the read-only overload documents. Its symbols
    are writable: a write changes the copy of the symbol in `drafts`, which
    `CorpusDrafts::commit` stores in the corpus.

    @param drafts The copies of the symbols. The object shares them.
    @return A DOM object exposing the corpus.
*/
MRDOCS_DECL
dom::Value buildCorpusDom(std::shared_ptr<CorpusDrafts> const& drafts);

/** Build a DOM object representing an entire corpus.

    The returned object is the single, shared navigable view of the
    corpus used by both the Handlebars generators (exposed as
    `@root.mrdocs.corpus`) and extension scripts (exposed as
    `ctx.corpus`). It exposes:

    @li `corpus.symbols` -- a lazy array over every symbol; each element
        materializes a reflection proxy for that symbol on access. The
        global namespace is not one of them.
    @li `corpus.globalNamespace` -- the proxy of the global namespace.
    @li `corpus.get id` -- decode a base58 id string and return that
        symbol's proxy, or null.
    @li `corpus.lookup name` -- look up a symbol by qualified name from
        the global namespace, or null. A second argument (a symbol object
        or a base58 id) resolves `name` relative to that scope instead.

    This overload yields read-only symbol proxies (the generator render
    path). The overload that takes @ref CorpusDrafts yields writable
    ones for the transforms.

    @param corpus The corpus to view.
    @return A DOM object exposing the corpus.
*/
MRDOCS_DECL
dom::Value buildCorpusDom(Corpus const& corpus);

/** Build the DOM value for a single symbol.

    Visits the symbol's polymorphic kind and returns a read-only reflection
    proxy for the concrete derived type: the same per-symbol object that
    `corpus.symbols` yields. A caller that wants to walk the corpus one
    symbol at a time (for example a generator serializing each symbol) uses
    this instead of reaching into the shape of @ref buildCorpusDom.

    @param sym The symbol to project.
    @return A DOM value proxying the symbol.
*/
MRDOCS_DECL
dom::Value buildSymbolDom(Symbol const& sym);

} // mrdocs

#endif // MRDOCS_API_METADATA_DOMCORPUS_HPP
