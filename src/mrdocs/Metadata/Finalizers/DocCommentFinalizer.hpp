//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_DOCCOMMENTFINALIZER_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_DOCCOMMENTFINALIZER_HPP

#include <optional>
#include <unordered_map>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <mrdocs/Support/ScopeExit.hpp>
#include <concepts>
#include <format>
#include <functional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

namespace mrdocs {

/** Finalizes a set of Info.

    This removes any references to SymbolIDs
    which do not exist.

    References which should always be valid
    are not checked.
*/
class DocCommentFinalizer {
    // A comparison function that sorts locations by:
    // 1) ascending full path
    // 2) descending line number
    // This is the most convenient order for users to fix
    // warnings in the source code. This is because fixing a problem
    // at a particular line, without this ordering, would invalidate
    // the line numbers of all subsequent warnings.
    struct WarningLocationCompare
    {
        bool
        operator()(Location const& lhs, Location const& rhs) const
        {
            if (lhs.FullPath != rhs.FullPath)
            {
                return lhs.FullPath < rhs.FullPath;
            }
            if (lhs.LineNumber != rhs.LineNumber)
            {
                return lhs.LineNumber > rhs.LineNumber;
            }
            return lhs.ColumnNumber > rhs.ColumnNumber;
        }
    };

    Corpus& corpus_;
    Config const& config_;
    report::Reporter& reporter_;

    /*  The URL of the page that documents each reference being resolved.

        Each entry is keyed by the address of a `doc::ReferenceInline`
        node. An entry is written for a reference with a lookup that ended on an
        entry of a tagfile: a name only a tagfile lists, or a dependency or
        implementation-defined symbol that a tagfile lists.

        Only the container that holds a reference node can replace it with a
        link, so the URL waits here until the traversal reaches that
        container. The keys are node addresses, so the map is cleared after
        the doc of each symbol.
    */
    std::unordered_map<doc::ReferenceInline const*, std::string> linked_;

    /* Broken references for which we have already emitted
       a warning.
     */
    std::set<std::pair<std::string, std::string>> refWarned_;

    /* The IDs of the symbols whose briefs are finalized.
     */
    std::set<SymbolID> finalized_brief_;

    /* The IDs of the symbols whose function metadata is finalized.
     */
    std::set<SymbolID> finalized_metadata_;

    /* The IDs of the symbols whose details are finalized.

        This is used to avoid recursion when finalizing
        references.
     */
    std::set<SymbolID> finalized_;

    /*  Warnings that should be emitted after finalization

        The warnings are initially stored in this container
        where the messages are sorted by location.

        This makes it easier for the user to go through
        the warnings in the order they appear in the source
        code and fix them.
     */
    std::map<Location, std::vector<std::string>, WarningLocationCompare> warnings_;

    // Total warning messages recorded (respects max-errors under warn-as-error).
    std::size_t warningCount_ = 0;
    bool warningLimitReached_ = false;

    // The functions declared at each location, which `siblingParamNames`
    // groups on its first call.
    mutable std::optional<
        std::unordered_map<std::string, std::vector<FunctionSymbol const*>>>
        functionsByLocation_;

public:
    DocCommentFinalizer(
        Corpus& corpus,
        Config const& config,
        report::Reporter& reporter)
        : corpus_(corpus)
        , config_(config)
        , reporter_(reporter)
    {
    }

    /** Finalize the doc for all symbols
    */
    void
    build();

private:
    /*  Change the doc of a symbol of the corpus through a copy, then store the doc.

        The corpus gives its symbols as const, and a step of the
        finalizer reads the corpus, with lookups and the docs of other
        symbols, while it changes a doc. So the step runs on a copy, and
        `Corpus::modify` stores the result in the symbol. When @p f takes
        an `Optional<DocComment>&`, the copy is the doc of the symbol.
        Otherwise @p f takes a `T&` and the copy is the whole symbol, of
        which `doc` is stored, and `Params` too for a `FunctionSymbol`:
        the step that documents special functions names their parameters.
        A step that writes any other field loses it. A copy equal to the
        symbol is not stored.

        @param I The symbol, held by the corpus.
        @param f The change of the copy.
    */
    template <class T, class F>
    void
    updateDoc(T const& I, F&& f)
    {
        if constexpr (std::invocable<F&, Optional<DocComment>&>)
        {
            Optional<DocComment> doc = I.doc;
            std::invoke(f, doc);
            MRDOCS_CHECK_OR(doc != I.doc);
            corpus_.modify(I.id, [&](Symbol& symbol) {
                symbol.doc = std::move(doc);
            });
        }
        else
        {
            T copy = I;
            std::invoke(f, copy);
            MRDOCS_CHECK_OR(copy != I);
            corpus_.modify<T>(I.id, [&](T& symbol) {
                symbol.doc = std::move(copy.doc);
                if constexpr (std::same_as<T, FunctionSymbol>)
                {
                    symbol.Params = std::move(copy.Params);
                }
            });
        }
    }

    /*  Return the Symbol that the name `text` refers to in the comment of `context`.

        It is the source of a `@copybrief` or `@copydoc`, found with
        `Corpus::lookup`. A name that only a tagfile lists is an error,
        because it has no Symbol.
    */
    Expected<Symbol const&>
    lookupSymbol(SymbolID const& context, std::string_view text) const;

    /*  Finalize the brief of a symbol

        This might mean copying the brief from another
        symbol (when there's a copybrief command) or
        populating it automatically (first paragraph).
     */
    void
    finalizeBrief(Symbol const& I);

    void
    copyBrief(Symbol const& ctx, DocComment& doc);

    void
    setAutoBrief(DocComment& doc) const;

    /*  Finalize the metadata copies

        Copy the details and metadata from other symbols to
        the current symbol context whenever the current
        context contains a reference to another symbol
        created with \@copydoc or \@copydetails.
     */
    void
    copyDetails(Symbol const& I);

    void
    copyDetails(Symbol const& ctx, DocComment& doc);

    /*  Populate the metadata of overloads

        This function populates the metadata of overloads
        with the metadata of the functions it overloads.
     */
    void
    generateOverloadDocs(OverloadsSymbol const&);

    /*  Resolve references in the doc

        This function traverses the doc tree
        of a symbol and resolves all references
        to other symbols.

        The references are resolved by looking
        up the symbol in the corpus and setting the ID of
        the reference.
     */
    void
    resolveReferences(Symbol const& I);

    /*  Resolve one reference to a symbol or a tagfile page.

        The corpus and its tagfiles are looked up at once. `geom::point`,
        listed only by a tagfile, stores its URL in `linked_` and keeps an
        invalid id, while a symbol of the project sets `ref.id`. A name found
        in neither warns once if `warn-broken-ref` is on, except in `std::`.

        @param allowLink Whether a tagfile location may be stored in
        `linked_`; false when the reference is not a child of a container
        that `linkExternalReferences` can edit, as for `@throws` and
        `@relates`.
     */
    void
    resolveReference(
        Symbol const& I,
        doc::ReferenceInline& ref,
        bool emitWarning,
        bool allowLink = true);

    /*  Replace the references of a container that a tagfile documents.

        Each reference found in `linked_` becomes a `doc::LinkInline` with
        the tagfile URL. A `doc::ReferenceInline` cannot hold a URL, and the
        templates would resolve the written text in the scope of the page
        rather than the one it was written in.
     */
    void
    linkExternalReferences(doc::InlineContainer& container);

    /*  Populate function doc from with missing fields

        This function populates the function doc with
        missing fields of special functions.
     */
    void
    generateAutoFunctionMetadata(FunctionSymbol const&);

    /*  Populate and resolve \@relates references

        This function populates the "relates" symbols
        of a doc (if the option is enabled), then
        finds the related symbols, resolves them.
        In other words, it also sets the inverse
        of the "relates" reference so that the related
        symbol also knows about the function that
        relates to it and can generate a link to it
        in the non-member functions section.
     */
    void
    processRelates(Symbol const& I)
    {
        MRDOCS_CHECK_OR(I.doc);
        updateDoc(I, [&](Optional<DocComment>& doc) {
            processRelates(I, *doc);
        });
    }

    void
    processRelates(Symbol const& I, DocComment& doc);

    void
    setAutoRelates(Symbol const& I, DocComment& doc);

    /* Normalize doc siblings

      We first do a post-order structural merge/flatten so that, by the time we
      run the tidy-up pass below, each container's children are already in a
      canonical form:

      - adjacent Text nodes are coalesced,
      - adjacent wrappers of the same kind/attributes are merged,
      - trivial same-type nesting is flattened.

      Doing this in a dedicated pass avoids backtracking and iterator
      invalidation in the tidy-up phase, and guarantees that the tidy-up can
      make a single linear scan over each child list without missing newly
      created adjacencies.
    */
    void
    normalizeSiblings(DocComment& doc);

    void
    normalizeSiblings(Symbol const& I)
    {
        MRDOCS_CHECK_OR(I.doc);
        updateDoc(I, [&](Optional<DocComment>& doc) {
            normalizeSiblings(*doc);
        });
    }

    /* Tidy up the doc:

       This function performs various bottom-up
       tidying operations on the doc, such as:

       - Remove any @copy* nodes that got left behind
       - Trimming leading and trailing empty inlines
       - Merging consecutive empty blocks (like HTML whitespace normalization)
       - Remove any blocks or inlines without content
         (especially after we do the trimming bottom up)
       - Unindenting code blocks.
    */
    void
    tidyUp(DocComment& doc);

    void
    tidyUp(Symbol const& I)
    {
        MRDOCS_CHECK_OR(I.doc);
        updateDoc(I, [&](Optional<DocComment>& doc) {
            tidyUp(*doc);
            if (doc->empty())
            {
                doc.reset();
            }
        });
    }

    /* Parse inlines in terminal text nodes.
    */
    void
    parseInlines(DocComment& doc);

    void
    parseInlines(Symbol const& I)
    {
        MRDOCS_CHECK_OR(I.doc);
        updateDoc(I, [&](Optional<DocComment>& doc) {
            parseInlines(*doc);
        });
    }

    /* Remove references to symbols that are not in the corpus

       This function traverses the symbol and DocComment
       tree of a symbol and removes all references
       to symbols that do not exist in the corpus.

       These are references clang was able to resolve
       when generating the AST, but which do not exist
       in the final MrDocs corpus, so they are invalid
       references in the context of MrDocs output.
    */
    void
    removeInvalidReferences(DocComment& doc);

    void
    removeInvalidReferences(Symbol const& I);

    /*  Check the documentation for problems and creates warnings

        We first collect all warnings and then print
        them at once at the end of the finalization
        process. This way, the warnings can be sorted
        by location and the user can fix them in order.
     */
    void
    emitWarnings();

    template<class... Args>
    void
    warn(
        Location const& loc,
        report::Located<std::string_view> const format,
        Args&&... args)
    {
        MRDOCS_CHECK_OR(config_.warnings);
        if (!warningBudgetRemaining())
        {
            warningLimitReached_ = true;
            return;
        }
        std::string const str =
            std::vformat(format.value, std::make_format_args(args...));
        warnings_[loc].push_back(str);
        ++warningCount_;
        if (reporter_.warnAsError()
            && config_.maxErrors > 0
            && warningCount_ >= config_.maxErrors)
        {
            warningLimitReached_ = true;
        }
    }

    template<class... Args>
    void
    warn(
        Symbol const& ctx,
        report::Located<std::string_view> const format,
        Args&&... args)
    {
        MRDOCS_CHECK_OR(config_.warnings);
        auto loc = getPrimaryLocation(ctx);
        warn(*loc, format, std::forward<Args>(args)...);
    }

    void
    warnUndocumented();

    void
    warnNoBrief();

    void
    warnDocErrors();

    void
    warnParamErrors(FunctionSymbol const& I);

    void
    warnParamErrors(MacroSymbol const& I);

    /** The named parameters of every other function declared at the same
        file, line, and column as I. Several functions at one location come
        from a macro expansion and share the one comment written above it,
        so a documented parameter that any of them has is valid. The
        grouping is built on the first call and kept.
    */
    std::vector<std::string_view>
    siblingParamNames(FunctionSymbol const& I) const;

    void
    warnNoParamDocs();

    void
    warnNoParamDocs(FunctionSymbol const& I);

    void
    warnNoParamDocs(MacroSymbol const& I);

    void
    warnUnnamedParams();

    void
    warnUnnamedParams(FunctionSymbol const& I);

    // The max-errors cap only applies when warnings are errors; otherwise the
    // full report is always shown.
    bool
    warningBudgetRemaining() const noexcept
    {
        return !reporter_.warnAsError()
            || config_.maxErrors == 0
            || warningCount_ < config_.maxErrors;
    }
};

} // mrdocs

#endif // MRDOCS_LIB_METADATA_FINALIZERS_DOCCOMMENTFINALIZER_HPP
