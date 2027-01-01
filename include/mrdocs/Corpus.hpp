//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_CORPUS_HPP
#define MRDOCS_API_CORPUS_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/ADT/Polymorphic.hpp>
#include <mrdocs/Config.hpp>
#include <mrdocs/detail/Corpus/SymbolSet.hpp>
#include <mrdocs/detail/Corpus/UndocumentedSymbol.hpp>
#include <mrdocs/detail/Corpus/NameIndex.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <algorithm>
#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mrdocs {

struct CorpusTestAccess;

namespace detail {
/// The compilation database that drives the extraction.
class MrDocsCompilationDatabase;
} // detail

/** The collection of declarations in extracted form.

    A corpus is a plain value holding the extracted symbols, so it can be
    moved freely and stays valid wherever it is built. It does not own the
    configuration: the @ref Config that drives a build is passed to @ref
    build, and again to whatever consumes the corpus (for example a
    @ref Generator). Use @ref build to produce one from a @ref Config.
*/
class MRDOCS_DECL
    Corpus
{
    // The global namespace. A corpus always has it, so it is not one of the
    // symbols that come and go in `symbols_`: loops, `size`, `insert`,
    // `extract` and `clear` leave it out, and `get` returns it for its ID.
    NamespaceSymbol global_{SymbolID::global};

    // Unordered set of the other `Symbol`s, hashed by their SymbolID
    // A symbol can be found in the set by the symbol itself or by its SymbolID.
    detail::SymbolSet symbols_;

    // An index of every symbol the tagfiles list, so that a lookup can step
    // into them from a symbol of the corpus. With `struct d : lib::tb {}`,
    // `resolve` finds `d::t` in the entry of `lib::tb`; `lookup` never does.
    detail::tagfile::TagfileIndex tagfileIndex_;

    // The index of names over the symbols of the corpus: the members of
    // every scope by name. `insert` adds each symbol to it and `extract`
    // removes it, from the first symbol on, so a lookup never walks the
    // members of a scope and never reads a stale table.
    detail::NameIndex nameIndex_;

    // Undocumented symbols.
    // We can potentially emit warnings for these symbols, but
    // finalization can suppress them if there's something that
    // justifies the lack of documentation.
    detail::UndocumentedSymbolSet undocumented_;

    friend class BaseMembersFinalizer;
    friend class HiddenFriendsFinalizer;
    friend class DocCommentFinalizer;
    friend class DerivedFinalizer;
    /// Writes the corpus as a tagfile, reading its symbols directly.
    friend class TagfileWriter;
    /// Builds a corpus from a compilation database the tests write.
    friend struct CorpusTestAccess;

public:
    /** The iterator type for the index of all symbols.

        A forward iterator over all symbols in the index but the global
        namespace, dereferencing to a reference to a const @ref Symbol.

        @seebelow
    */
    class iterator;

    /** The result of resolving a name: the symbol of the corpus, the page of a tagfile, or both.

        `symbol()` and `tagfileURL()` do not say where a link goes: a
        generator may write no page for a symbol, and only it knows. The
        result must not outlive the corpus, nor be used after the corpus
        moves.

        # Example
        For a corpus that holds `geom::point` as a dependency, and a tagfile
        that lists it under `https://geom.example/`:

        @code{.cpp}
        Corpus::Resolved const point = corpus.resolve("geom::point").value();
        Optional<Symbol const&> const symbol = point.symbol();
        bool const listed = point.fromTagfile();
        Optional<std::string> const url = point.tagfileURL();
        assert(symbol);
        assert(listed);
        assert(url == "https://geom.example/point.html");
        @endcode
    */
    class MRDOCS_DECL Resolved
    {
        friend class Corpus;

        // The corpus the name was resolved in, which the URL is read from
        Corpus const* corpus_ = nullptr;

        // The symbol of the corpus the name names, or null, as for a name only a
        // tagfile lists. For a specialization only a tagfile documents, it is the
        // primary template.
        Symbol const* symbol_ = nullptr;

        // The entry of a tagfile the name names, set when the name is only in a
        // tagfile, names a dependency a tagfile lists, or is a specialization
        // only a tagfile documents. It stays empty for other symbols.
        Optional<detail::tagfile::EntryIndex> entry_;

        // Whether `entry_` is of a specialization that the corpus does not
        // hold, so that `symbol_` is its primary template
        bool namesTagfileSpecialization_ = false;

    public:
        /** Return the symbol of the corpus the name names, or nothing.

            A name that only the tagfiles document, and that the corpus
            does not hold even as a dependency, has no symbol.

            @return The symbol of the corpus the name names, or nothing.
        */
        Optional<Symbol const&>
        symbol() const noexcept
        {
            MRDOCS_CHECK_OR(symbol_, {});
            return *symbol_;
        }

        /** Return true when the name is a specialization that only a tagfile documents.

            `symbol()` is then the primary template, and `tagfileURL()` says more
            about the name than the page of that template.

            @return Whether only a tagfile documents the specialization.
        */
        bool
        namesTagfileSpecialization() const noexcept
        {
            return namesTagfileSpecialization_;
        }

        /** Return true when a tagfile lists the name and the project does not declare it.

            It is true as well for a specialization only a tagfile documents. No
            generator writes a page for such a name, so the tagfile page is the
            link. It is false for an implementation-defined symbol, which the
            project hides.

            @return Whether the link of the name is the page of a tagfile.
        */
        bool
        fromTagfile() const noexcept
        {
            return entry_.has_value();
        }

        /** Return the URL of the page where a tagfile documents the name, or nothing.

            A regular symbol has a URL too when a tagfile lists it. An
            implementation-defined symbol has none, and neither has an entry with
            an empty anchor file.

            @return The URL of the page of the tagfile, or nothing.
        */
        Optional<std::string>
        tagfileURL() const;

    private:
        Resolved() noexcept = default;
    };

    /** Options to visit the members of a Symbol.
    */
    struct MRDOCS_VISIBLE VisitMembersOptions
    {
        /// Whether to skip inherited members whose parent is not the Symbol
        bool skipInherited = false;
    };

    /** Options to write the qualified name of a Symbol.
    */
    struct MRDOCS_VISIBLE QualifiedNameOptions
    {
        /// Whether to write the template arguments of a specialization, as in `lib::box<int>::get`
        bool templateArguments = false;
    };

    // A corpus moves but is not copied: its name index points at the
    // symbols the corpus owns, so a copy would point into the original. A
    // move keeps the address of every symbol but the global namespace. No
    // scope lists that one, so the index has no pointer to it.
    Corpus(Corpus const&) = delete;
    Corpus(Corpus&&) = default;
    Corpus& operator=(Corpus const&) = delete;
    Corpus& operator=(Corpus&&) = default;

    /** Build a Corpus from a configuration.

        The compilation database comes from the configuration: a
        `compile_commands.json`, a `CMakeLists.txt`, or `source-root` and
        `input`.

        @param config The Config used for extraction.
        @param reporter The reporter of the run. The corpus does not keep it.
        @return The populated Corpus on success, otherwise an Error.
    */
    static Expected<Corpus>
    build(
        Config const& config,
        report::Reporter& reporter);

    //--------------------------------------------

    /** Return the begin iterator for the index of all symbols.

        The global namespace is not one of them: read it with
        @ref globalNamespace.
    */
    iterator
    begin() const noexcept;

    /** Return the end iterator for the index.
    */
    iterator
    end() const noexcept;

    /** Return true when the corpus contains no symbols.

        The global namespace is always there and does not count.

        @return true if the corpus is empty, otherwise false.
    */
    bool
    empty() const noexcept;

    /** Return the number of symbols in the corpus.

        The global namespace is always there and does not count.

        @return The number of symbols in the corpus.
    */
    std::size_t
    size() const noexcept
    {
        return symbols_.size();
    }

    /** Return an iterator to the symbol with the matching ID, or `end()`.

        Use @ref get for the symbol itself, and @ref exists to only test for
        it.

        The global namespace is not in the loops of a corpus, and its iterator
        comes before `begin()`:

        @code{.cpp}
        Corpus::iterator it = corpus.find(SymbolID::global);
        assert(&*it == &corpus.globalNamespace());
        assert(++it == corpus.begin());
        @endcode

        @param id The ID of the symbol.
        @return The iterator, or `end()` when the corpus has no symbol with that
        ID.
    */
    iterator
    find(SymbolID const& id) const noexcept;

    /** Return a range of const Symbol objects for the specified Symbol IDs.

        @param range A range of Symbol IDs.
        @return A view of the matching const Symbols.
    */
    template <range_of<SymbolID> R>
    auto
    find(R&& range) const;

    /** Return a reference to the symbol with the matching ID, or nothing.

        @param id The ID of the symbol.
        @return The symbol, or an empty `Optional` when the corpus has none
        with that ID.
    */
    Optional<Symbol const&>
    get(SymbolID const& id) const noexcept;

    /** Return a reference to the symbol of kind `T` with the matching ID, or nothing.

        @tparam T The kind of symbol to look for.
        @param id The ID of the symbol.
        @return The symbol, or an empty `Optional` when the ID is missing or the
        symbol is not a `T`.
    */
    template <std::derived_from<Symbol> T>
    Optional<T const&>
    get(SymbolID const& id) const noexcept
    {
        Optional<Symbol const&> const I = get(id);
        if (!I || I->Kind != T::kind_id)
        {
            return std::nullopt;
        }
        return Optional<T const&>(static_cast<T const&>(*I));
    }

    /** Return the template a class with template arguments comes from.

        The arguments pick the explicit specialization, the most specialized
        partial specialization that matches, or the primary template.
        Candidates the corpus holds only as dependencies are not considered.

        # Example
        @code{.cpp}
        template<class T, class U> struct pair { void swap(); };
        template<class T> struct pair<T, int> { void swap(); };
        struct user { friend void pair<char, int>::swap(); };
        @endcode
        The instantiation `pair<char, int>` comes from `pair<T, int>`, and
        `pair<char, long>` from the primary template.

        @param instantiation The class with template arguments.
        @return The template or specialization the arguments select. It is
        empty when the symbol is not a class with template arguments, when it
        sits inside a specialization, and when no template of the corpus can
        be told to be the one.
    */
    Optional<Symbol const&>
    getTemplate(Symbol const& instantiation) const;

    /** Return the Symbol for the matching string in a given context.

        The name is looked up in `context`, then in each scope around it. Among
        overloads, the parameters written in the name pick one; of equal
        matches, the first in member order wins.

        # Example
        In a namespace `A`, `B::C` finds `A::B::C`.

        @note A name only a tagfile documents has no Symbol, so this function
        fails for it. @ref resolve(SymbolID const&, std::string_view) const
        returns the tagfile entry.

        @param context The context to look up the symbol in.
        @param name The name of the symbol to look up.
        @return The matching Symbol, or an Error when nothing has the name,
        the name cannot be parsed, the context is not in the corpus, or only
        a tagfile documents the name.
    */
    Expected<Symbol const&>
    lookup(SymbolID const& context, std::string_view name) const;

    /** Return the Symbol for the matching string in the global context.

        @copydetails lookup(SymbolID const&, std::string_view) const
    */
    Expected<Symbol const&>
    lookup(std::string_view name) const
    {
        return lookup(SymbolID::global, name);
    }

    /** Resolve a name to a symbol of the corpus or a page of a tagfile.

        The name is read from the scope of `context`, then from each scope
        around it. A name can go from the corpus into a tagfile, never back. A
        regular or see-below symbol wins over a tagfile entry with its name; a
        dependency or implementation-defined symbol does not hide it. Safe to
        call from several threads.

        # Example
        With a corpus that holds `geom` as a dependency, and a tagfile of
        `geom` that lists `geom::polygon` and its member `area`:

        @code{.cpp}
        Symbol const& proj = corpus.lookup("proj").value();
        Corpus::Resolved const area =
            corpus.resolve(proj.id, "geom::polygon::area").value();
        bool const listed = area.fromTagfile();
        Optional<std::string> const url = area.tagfileURL();
        assert(listed);
        assert(url == "https://geom.example/polygon.html#area");
        @endcode

        @param context The symbol the name is written in.
        @param name The name to look up.
        @return What the name resolves to, otherwise an Error.
    */
    Expected<Resolved>
    resolve(SymbolID const& context, std::string_view name) const;

    /** Resolve a name from the global namespace.

        A name that only holds inside a scope of the corpus is not found from
        here.

        # Example
        @code{.cpp}
        Corpus::Resolved const point = corpus.resolve("geom::point").value();
        Optional<std::string> const url = point.tagfileURL();
        assert(url == "https://geom.example/point.html");
        @endcode

        @param name The name to look up.
        @return What the name resolves to, otherwise an Error.
    */
    Expected<Resolved>
    resolve(std::string_view name) const
    {
        return resolve(SymbolID::global, name);
    }

    /** Return true if a Symbol with the specified symbol ID exists.
    */
    bool
    exists(SymbolID const& id) const noexcept
    {
        return get(id).has_value();
    }

    /** Return the global namespace.

        Every corpus has it. It is not one of the symbols a loop visits, and
        @ref get returns it for `SymbolID::global`. Change it with
        @ref modify. The reference does not outlive a move of the corpus.
    */
    NamespaceSymbol const&
    globalNamespace() const noexcept;

    /** Visit the specified Symbol IDs.

        @param range A range of SymbolID objects.
        @param f The function called with each symbol, followed by `args...`.
        @param args The arguments to pass to the function.
    */
    template <range_of<SymbolID> R, class F, class... Args>
    void
    visitIDs(R&& range, F&& f, Args&&... args) const
    {
        for (SymbolID const& id : range)
        {
            Optional<Symbol const&> const I = get(id);
            MRDOCS_CHECK_OR_CONTINUE(I);
            visit(*I, std::forward<F>(f), std::forward<Args>(args)...);
        }
    }

    /** Visit the direct members of a symbol, with options.

        # Example
        With `struct base { void f(); };` and
        `struct derived : base { void g(); };`, `skipInherited` leaves out `f`:

        @code{.cpp}
        constexpr Corpus::VisitMembersOptions own{.skipInherited = true};
        Symbol const& symbol = corpus.lookup("derived").value();
        std::vector<std::string> names;
        corpus.visitMembers<own>(symbol.asRecord(), [&](Symbol const& member) {
            names.push_back(member.Name);
        });
        assert(names == std::vector<std::string>{"g"});
        @endcode

        @tparam Opts The options of the visit.
        @param I The symbol that holds the members.
        @param f The function called with each member.
        @param args Extra arguments passed to `f`.
    */
    template <VisitMembersOptions Opts, SymbolParent T, class F, class... Args>
    void
    visitMembers(T const& I, F&& f, Args&&... args) const;

    /** Visit all direct members of a symbol, the inherited ones included.

        The members of a member are not visited.

        # Example
        With `struct outer { struct inner { int x; }; };`:

        @code{.cpp}
        Symbol const& outer = corpus.lookup("outer").value();
        std::vector<std::string> names;
        corpus.visitMembers(outer.asRecord(), [&](Symbol const& member) {
            names.push_back(member.Name);
        });
        assert(names == std::vector<std::string>{"inner"});
        @endcode

        @param I The symbol that holds the members.
        @param f The function called with each member.
        @param args Extra arguments passed to `f`.
    */
    template <SymbolParent T, class F, class... Args>
    void
    visitMembers(T const& I, F&& f, Args&&... args) const
    {
        visitMembers<VisitMembersOptions{}>(
            I, std::forward<F>(f), std::forward<Args>(args)...);
    }

    /** Populate `temp` with the fully qualified name of `I`.
        @param I The Symbol to get the qualified name for.
        @param temp The string to store the result in.
    */
    void
    qualifiedName(
        Symbol const& I,
        std::string& temp) const;

    /** Return the fully qualified name of `I`.
    */
    std::string
    qualifiedName(Symbol const& I) const
    {
        std::string temp;
        qualifiedName(I, temp);
        return temp;
    }

    /** Return the fully qualified name of `I`, with options.

        # Example
        @code{.cpp}
        namespace lib {
        template <class T> struct box;
        template <> struct box<int> { int get(); };
        }
        @endcode

        With `get` as the symbol of the member function:

        @code{.cpp}
        assert(corpus.qualifiedName(get) == "lib::box::get");
        assert(corpus.qualifiedName(get, {.templateArguments = true}) ==
            "lib::box<int>::get");
        @endcode

        @param I The Symbol to name.
        @param options The options of the name.
        @return The name, which is empty for the global namespace.
    */
    std::string
    qualifiedName(Symbol const& I, QualifiedNameOptions const& options) const;

    /** Populate `result` with a qualified name relative to `context`.
        @param I The Symbol to name.
        @param context The context used to qualify the name.
        @param result Output string receiving the name.
    */
    void
    qualifiedName(
        Symbol const& I,
        SymbolID const& context,
        std::string& result) const;

    /** Return the qualified name of `I` relative to `context`.
    */
    std::string
    qualifiedName(Symbol const& I, SymbolID const& context) const
    {
        std::string temp;
        qualifiedName(I, context, temp);
        return temp;
    }

    /** Finalize the corpus.
    */
    void
    finalize(Config const& config, report::Reporter& reporter);

    /** Return the URL for the specified symbol in a tagfile.

        The tagfiles are the `input-tagfiles` of the configuration and the
        bundled cppreference one. It takes a symbol rather than a written name
        because the source may spell the name another way, as with a namespace
        alias. A regular symbol has a URL too when a tagfile lists it, so a
        generator asks only for a symbol it writes no page for.

        # Example
        With `void f(other_lib::thing);`, `other_lib` excluded, and a tagfile
        that lists `other_lib::thing`:

        @code{.cpp}
        Optional<std::string> const url = corpus.tagfileURL(thing);
        assert(url == "https://other_lib.example/thing.html");
        @endcode

        @param symbol The symbol.
        @return The URL of the tagfile page that documents the symbol, or
        nothing when no tagfile lists it or its entry has no anchor file.
    */
    Optional<std::string>
    tagfileURL(Symbol const& symbol) const;

    /** Add a copy of a symbol to the corpus and to its name index.

        A lookup finds the symbol by name only when a scope lists it as a
        member: adding it to its parent is the caller's job. An insertion may
        invalidate iterators, never references to symbols. A null symbol or a
        repeated ID is rejected.

        @param symbol The symbol to copy into the corpus.
        @return `true` when the corpus took a copy of the symbol.
    */
    bool
    insert(Polymorphic<Symbol> const& symbol);

    /** Move a symbol into the corpus and its name index.

        The rules of the copying overload apply. A rejected @p symbol is left as
        it was.

        @param symbol The symbol to move into the corpus.
        @return `true` when the corpus took the symbol.
    */
    bool
    insert(Polymorphic<Symbol>&& symbol);

    /** Add a copy of a symbol of a derived type to the corpus.

        @tparam T The type of the symbol, derived from @ref Symbol.
        @param symbol The symbol to copy into the corpus.
        @return `true` when the corpus took a copy of the symbol.
    */
    template <std::derived_from<Symbol> T>
    requires (!std::same_as<T, Symbol>) &&
        std::constructible_from<Polymorphic<Symbol>, T const&>
    bool
    insert(T const& symbol)
    {
        return insert(Polymorphic<Symbol>(symbol));
    }

    /** Move a symbol of a derived type into the corpus.

        @tparam T The type of the symbol, derived from @ref Symbol.
        @param symbol The symbol to move into the corpus.
        @return `true` when the corpus took the symbol.
    */
    template <std::derived_from<Symbol> T>
    requires (!std::same_as<T, Symbol>) &&
        (!std::is_lvalue_reference_v<T>) &&
        std::constructible_from<Polymorphic<Symbol>, T>
    bool
    insert(T&& symbol)
    {
        return insert(Polymorphic<Symbol>(std::forward<T>(symbol)));
    }

    /** Move a symbol held as a `Polymorphic` of its derived type into the corpus.

        A rejected @p symbol is left as it was.

        @tparam T The type of the symbol, derived from @ref Symbol.
        @param symbol The symbol to move into the corpus.
        @return `true` when the corpus took the symbol.
    */
    template <std::derived_from<Symbol> T>
    requires (!std::same_as<T, Symbol>)
    bool
    insert(Polymorphic<T>&& symbol)
    {
        MRDOCS_CHECK_OR(
            !symbol.valueless_after_move() && !exists(symbol->id), false);
        return insert(Polymorphic<Symbol>(
            std::in_place_type<T>, std::move(*symbol)));
    }

    /** Add a copy of a symbol held as a `Polymorphic` of its derived type to the corpus.

        @tparam T The type of the symbol, derived from @ref Symbol.
        @param symbol The symbol to copy into the corpus.
        @return `true` when the corpus took a copy of the symbol.
    */
    template <std::derived_from<Symbol> T>
    requires (!std::same_as<T, Symbol>)
    bool
    insert(Polymorphic<T> const& symbol)
    {
        MRDOCS_CHECK_OR(
            !symbol.valueless_after_move() && !exists(symbol->id), false);
        return insert(Polymorphic<Symbol>(std::in_place_type<T>, *symbol));
    }

    /** Take a symbol out of the corpus and its name index, and return it.

        The ID stays in the members of the parent. An extraction invalidates
        iterators to the symbol, so a walk collects the IDs first.

        @param id The ID of the symbol.
        @return The symbol, or a null `Polymorphic<Symbol>` for an unknown ID
        or the global namespace.
    */
    Polymorphic<Symbol>
    extract(SymbolID const& id);

    /** Take a symbol of kind `T` out of the corpus and return it as a `Polymorphic<T>`.

        For an unknown ID, another kind or the global namespace, the corpus
        is left as it was.

        @tparam T The kind of the symbol.
        @param id The ID of the symbol.
        @return The symbol, or a null `Polymorphic<T>`.
    */
    template <std::derived_from<Symbol> T>
    requires (!std::same_as<T, Symbol>)
    Polymorphic<T>
    extract(SymbolID const& id)
    {
        MRDOCS_CHECK_OR(
            id != SymbolID::global && get<T>(id).has_value(),
            nullOf<Polymorphic<T>>());
        Polymorphic<Symbol> held = extract(id);
        return Polymorphic<T>(
            std::in_place_type<T>, std::move(static_cast<T&>(*held)));
    }

    /** Remove every symbol from the corpus and its name index.

        The global namespace stays, without its members, using directives and
        documentation, which can name symbols that are gone. @ref empty is
        then `true`.
    */
    void
    clear();

    /** Change one symbol of the corpus, and its entry in the name index, with a function.

        The symbols are const in the table, so this is the way to change one:
        it is taken out, changed and put back, at the same address. While @p f
        runs, the corpus does not hold it, so @p f must not look names up. When
        @p f gives it the ID of another symbol, it keeps its old ID and the
        call returns `false`. The global namespace stays in place and always
        keeps its ID. A walk collects the IDs first, since a call may
        invalidate iterators.

        # Example
        @code{.cpp}
        void rename(RecordSymbol& widget) { widget.Name = "gadget"; }
        bool const changed = corpus.modify<RecordSymbol>(widgetId, rename);
        assert(changed);
        Expected<Symbol const&> const gadget = corpus.lookup("proj::gadget");
        bool const found = gadget.has_value();
        assert(found);
        @endcode

        @tparam T The kind of the symbol, or @ref Symbol for any kind.
        @param id The ID of the symbol.
        @param f The change, called once.
        @return `true` when a symbol of kind `T` was changed and put back under
        the ID @p f gave it.
    */
    template <std::derived_from<Symbol> T = Symbol, class F>
    bool
    modify(SymbolID const& id, F&& f);

private:
    // Make an empty corpus: a global namespace with no members, which the
    // name index holds from the start. Only `build` starts from it.
    Corpus();

    /*  Build a corpus from a configuration and a compilation database.

        The public `build` calls it with the database of the configuration.
    */
    static Expected<Corpus>
    build(
        Config const& config,
        detail::MrDocsCompilationDatabase const& compilations,
        report::Reporter& reporter);

    // Change the global namespace and its entry in the name index. Return
    // false, and keep its ID, when `f` gives it another one.
    bool
    modifyGlobalNamespace(std::function<void(NamespaceSymbol&)> const& f);
};

/** Convert a corpus to a DOM object with writable symbols, as transforms get it.

    A script reads it as `ctx.corpus`. It works like a JavaScript `Set` of
    symbols:

    @code{.js}
    for (const symbol of corpus) { symbol.name; }
    const records = [...corpus].filter((s) => s.kind === "record");
    corpus.lookup("lib::circle").name = "disk";
    corpus.delete(corpus.lookup("lib::square"));
    @endcode

    @li `size` is the number of symbols.
    @li `globalNamespace` is the global namespace. A corpus always has it, so
    it is not one of the symbols: loops, `size`, `delete` and `clear` leave
    it out.
    @li `get(id)` and `lookup(name, scope)` return a symbol, or null.
    @li `has(idOrSymbol)` tells whether the corpus holds a symbol.
    @li `values()` returns an iterator, and `forEach(fn)` calls
    `fn(symbol, symbol, corpus)`.
    @li `add(symbol)` builds a symbol of `symbol.kind` with `symbol.id` and
    returns the corpus. An ID that is invalid or taken is an error.
    @li `delete(idOrSymbol)` returns whether it removed a symbol, and `clear()`
    calls @ref Corpus::clear.

    These keys are read-only, and a script can add others to the object.

    # Changes to the corpus
    A write to a symbol object calls @ref Corpus::modify, so a new `name` is in
    the name index at once. A write of `id` moves the symbol to the new ID, and
    the object follows it. Every field of the object of a deleted symbol
    is `undefined`, also when a script adds a symbol with the same ID.
    Neither `add` nor `delete` changes the members of the parent.

    A script gets the same object for a symbol while it holds it, and so for each
    part of the symbol and each function of the corpus:

    @code{.js}
    corpus.get(symbol.id) === symbol;  // true
    symbol.doc === symbol.doc;         // true
    corpus.lookup === corpus.lookup;   // true
    @endcode

    An element of a list has another object after a write that makes the list
    grow. `equals` compares what two objects represent, so it is still true:

    @code{.js}
    const first = f.params[0];
    f.params.push({name: "last"});
    first.equals(f.params[0]);  // true, also when first !== f.params[0]
    @endcode

    A script can change the corpus inside a loop. The loop skips a symbol
    deleted before its turn, visits an added one last, and visits each symbol
    once even when its `id` changes.

    # Lifetime of ctx.corpus
    The transforms of a run share one object. A script can keep `ctx.corpus`,
    which is still `ctx.corpus` in the next transform, with the keys the
    script added. Its loops visit the symbols that the earlier transforms left,
    also the ones a transform in C++ added. An iterator that `values` returned
    is valid until its transform ends.

    After the last transform the object is no longer valid. Every use of it, of a
    function of it or of the object of a symbol is an error from then on, which
    says to use the `ctx` of the current callback. Each generator receives a
    `ctx.corpus` of its own, which is valid until the generator returns.

    @param corpusObject The value that receives the object. It is a new object
    each time.
    @param corpus The corpus, which must outlive the object and stay where it
    is while a script uses it. The object keeps the address of each symbol. When
    C++ code adds or deletes symbols later, convert the corpus again: the loops
    of the old object miss the added ones, and are undefined behavior after a
    deletion.
*/
MRDOCS_DECL
void
tag_invoke(dom::ValueFromTag, dom::Value& corpusObject, Corpus& corpus);

/** Convert a corpus to a read-only DOM object, as generators get it.

    It has the keys of the object of a corpus that is not `const`, except
    `add`, `delete` and `clear`, and a write to a symbol is an error. The
    object holds the keys that a script adds to it, so each thread needs its
    own.

    @param corpusObject The value that receives the object.
    @param corpus The corpus, which must outlive the object, and must not
    change during a loop over the object.
*/
MRDOCS_DECL
void
tag_invoke(dom::ValueFromTag, dom::Value& corpusObject, Corpus const& corpus);

} // mrdocs

#include <mrdocs/impl/Corpus.hpp>

#endif // MRDOCS_API_CORPUS_HPP
