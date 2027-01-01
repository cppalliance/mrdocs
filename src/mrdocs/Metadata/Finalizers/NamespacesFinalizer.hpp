//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_NAMESPACESFINALIZER_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_NAMESPACESFINALIZER_HPP

#include <mrdocs/Corpus.hpp>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mrdocs {

/** Finalizes the namespaces in corpus.

    Namespaces might be removed or have
    their extraction mode updated depending
    on its members.
*/
class NamespacesFinalizer
{
    Corpus& corpus_;
    Config const& config_;
    report::Reporter& reporter_;

    // The alias that stays for each repeated one, which is not in the corpus
    //
    // With `using T = int` in `lib::v2` and in `lib`, the key is the ID of
    // `lib::v2::T` and the value is the ID of `lib::T`.
    std::unordered_map<SymbolID, SymbolID> keptAliases_;

public:
    enum class FinalizerResult {
        None,
        Removed,
        Changed
    };

    NamespacesFinalizer(
        Corpus& corpus,
        Config const& config,
        report::Reporter& reporter)
        : corpus_(corpus)
        , config_(config)
        , reporter_(reporter)
    {}

    void
    build()
    {
        Optional<Symbol const&> info = corpus_.get(SymbolID::global);
        MRDOCS_CHECK_OR(info);
        MRDOCS_ASSERT(info->isNamespace());
        operator()(info->asNamespace());
        renameRepeatedAliases();
    }

    FinalizerResult
    operator()(NamespaceSymbol const& namespaceSymbol);

    /** Move the members of the inline namespaces of a namespace to it.

        This is the `move` setting of `inline-namespace-members`. A program
        names the result as `lib::f` for a function `f` of `lib::v2`.

        # Conflicts
        Here, `lib::draw(1)` does not compile, since it names two functions:

        @code{.cpp}
        namespace lib {
        inline namespace v2 { void draw(int); void line(int); }
        void draw(int);
        void line(char*);
        }
        @endcode

        A member that conflicts does not move. It is removed from the corpus
        with a warning, along with its own members, and the `draw` declared
        in `lib` stays. The two `line` are overloads, so both are in `lib`.

        When two inline namespaces of `lib` declare `draw(int)`, neither of
        the two moves.

        # Repeated aliases
        When `lib::v2` and `lib` both have `using T = int`, there is no
        conflict, and only `lib::T` stays. It gets the documentation of
        `lib::v2::T` when it has none. The names that link to the removed
        alias change in `renameRepeatedAliases`.

        # Result
        The inline namespaces are then removed from the corpus, so
        `lib::v2::line` names nothing.

        @param id The namespace around the inline namespaces.
        @param inlineNamespaces The inline namespaces that `id` lists. The
        ones inside them were moved before.
    */
    void
    moveInlineMembers(
        SymbolID const& id, std::span<SymbolID const> inlineNamespaces);

    /** Change the names of each repeated alias to link to the one that stays.

        For `void f(T)` in `lib::v2`, the `T` links to `lib::T` when `lib`
        has the same alias as `lib::v2`.

        # Complexity
        Linear in the size of the corpus, and constant when `moveInlineMembers`
        found no repeated alias.
    */
    void
    renameRepeatedAliases();

    /** Remove a symbol from the corpus, with its members and their members.

        A hidden friend of a removed class goes too.

        @param id The symbol to remove.
        @param removed The IDs of the removed symbols are added here.
    */
    void
    extractWithMembers(
        SymbolID const& id, std::unordered_set<SymbolID>& removed);
};

} // mrdocs

#endif // MRDOCS_LIB_METADATA_FINALIZERS_NAMESPACESFINALIZER_HPP
