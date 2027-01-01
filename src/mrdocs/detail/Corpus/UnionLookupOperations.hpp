//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_UNIONLOOKUPOPERATIONS_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_UNIONLOOKUPOPERATIONS_HPP

#include "CorpusLookupOperations.hpp"
#include "NameNode.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/TypeTraits/Concepts.hpp>
#include <mrdocs/detail/Corpus/FunctionSignature.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include <mrdocs/detail/Corpus/TemplateSignature.hpp>
#include <mrdocs/detail/Corpus/NodeAndText.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <cstddef>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs::detail {

/*  The symbols of a corpus and the entries of its tagfiles, as one source of the lookup.

    # Example
    The project adds a function to the namespace of a library, which a
    tagfile documents with the class `error`:
    @code{.cpp}
    namespace lib { void retry(); }
    @endcode
    @code{.xml}
    <compound kind="struct"><name>lib::error</name>...</compound>
    @endcode
    The namespace is one node with the members of both:
    @code{.cpp}
    UnionLookupOperations const source(corpusOperations, files);
    LookupState<NameNode> state;
    NameNode const root = source.global();
    NameNode const lib = resolveName(source, state, root, "lib");
    NameNode const retry = resolveName(source, state, lib, "retry");
    NameNode const error = resolveName(source, state, lib, "error");
    Symbol const* const symbol = retry.symbol();
    Optional<tagfile::EntryIndex> const entry = error.entry();
    assert(symbol == libRetry);
    assert(entry == libError);
    @endcode

    # A single source
    Another project derives a class from `lib::error`, and sees `lib::error`
    through a stub that leaves its members out:
    @code{.cpp}
    namespace lib { struct error {}; }
    struct failure : lib::error {};
    @endcode
    The tagfile lists the function `what` of the class:
    @code{.xml}
    <compound kind="struct"><name>lib::error</name>
      <member kind="function"><name>what</name>...</member>
    </compound>
    @endcode
    A lookup of `failure::what` in the corpus or in the tagfile alone finds
    nothing. The lookup in both, with `source` and `root` made as above,
    finds the entry:
    @code{.cpp}
    std::string_view const reference = "failure::what";
    LookupState<Symbol const*> symbolState;
    Symbol const* const global = corpusOperations.global();
    Symbol const* const inCorpus =
        resolveName(corpusOperations, symbolState, global, reference);
    assert(inCorpus == nullptr); // no `what` in `failure` or its base
    Optional<tagfile::EntryIndex> const inTagfile =
        findByQualifiedName(files, reference);
    assert(!inTagfile); // no class `failure`
    NameNode const what = resolveName(source, state, root, reference);
    Optional<tagfile::EntryIndex> const inBoth = what.entry();
    assert(inBoth == libErrorWhat);
    @endcode

    A node is a symbol, an entry, or both. With a symbol, an operation reads the
    symbol, which has more data than the entry. The members and the base classes
    are those of both. The entry of a symbol is looked up by name only for these
    two.

    # A specialization of the project
    The project can declare `template <> struct lib::box<int>` when a tagfile
    lists only the class template `lib::box`. The page of the template documents
    the specialization, but the two have other members. `visibleMembers` and
    `bases` do not read that entry for the specialization.

    # A node with only an entry
    The scope, the members and the names of an entry are found only in the
    tagfiles. A tagfile can write the name of a class of another project, and a
    class of this project with the same name is another class.
*/
class UnionLookupOperations
{
    // The symbols of the project, such as `lib::retry`
    CorpusLookupOperations corpus_;

    // The entries of the tagfiles, such as `lib::error`
    tagfile::TagfileIndex const* files_;

public:
    // A declaration of the project, of a tagfile, or of both
    using Node = NameNode;

    /*  Construct the source of a corpus and its tagfiles.

        @param files The index of the tagfiles, which must outlive the source.
    */
    UnionLookupOperations(
        CorpusLookupOperations const& corpus,
        tagfile::TagfileIndex const& files) noexcept
        : corpus_(corpus)
        , files_(&files)
    {
    }

    /*  Return the entry of the tagfiles that documents a symbol, or nothing.

        The name with the inline namespaces, as `lib::v1::retry`, is looked up
        first, and then `lib::retry`. A specialization that no tagfile lists gets
        the entry of its class template.
    */
    Optional<tagfile::EntryIndex>
    entryOf(Symbol const& symbol) const;

    // The members the `LookupSource` concept requires

    /*  Return the global namespace, of the corpus and of the tagfiles.
    */
    Node
    global() const;

    /*  Return the scope of the symbol of a node, or the one of its entry when it has no symbol. */
    Node
    parent(Node const& node) const;

    /*  Return the members of a scope with the name of a component: the symbols, and then the entries.

        A declaration that both have is in the result twice.
    */
    std::vector<Node>
    visibleMembers(Node const& scope, ParsedRefComponent const& component) const;

    /*  Return the base classes of a class: those of its symbol, and then those of its entry.

        For `failure`, the only one has the text `lib::error`. A base class that
        both have is in the result twice.

        @return A view of the base classes, valid while the class does not change and
        no tagfile is added.
    */
    range_of<NodeAndText<Node>> auto
    bases(Node const& record) const
    {
        auto const ofSymbol = corpus_.bases(record.symbol());
        auto const ofEntry = files_->bases(entryIn(record));
        std::size_t const symbolCount = ofSymbol.size();
        std::size_t const count = symbolCount + ofEntry.size();
        // With `|` in place of the call, Clang 23 rejects the library of GCC 14.2
        return std::views::transform(
            std::views::iota(std::size_t(0), count),
            [ofSymbol, ofEntry, symbolCount](std::size_t const i)
            {
                return i < symbolCount
                    ? asUnion(ofSymbol[i])
                    : asUnion(ofEntry[i - symbolCount]);
            });
    }

    /*  Return the target of an alias. */
    NodeAndText<Node>
    aliasTarget(Node const& alias) const;

    /*  Return the kind of a node. */
    SymbolKind
    kind(Node const& node) const noexcept;

    /*  Return the name of a node, without its scopes. */
    std::string_view
    name(Node const& node) const noexcept;

    /*  Return the type of a typedef, or nothing. */
    Optional<Polymorphic<Type>>
    aliasedType(Node const& node) const;

    /*  Return the function signature of a node. */
    FunctionSignature
    function(Node const& node) const;

    /*  Return the template signature of a node. */
    TemplateSignature
    templ(Node const& node) const;

    /*  Return the template arguments in the text of a tagfile, such as ` int ` for `box< int >`.

        It is empty for a symbol.
    */
    std::string_view
    argumentsText(Node const& node) const;

private:
    /*  Return a name of one of the two sources, with its node as a `NameNode`. */
    template <class SourceNode>
    static
    NodeAndText<Node>
    asUnion(NodeAndText<SourceNode> name)
    {
        return {NameNode(name.node), std::move(name.text), name.lookupFirst};
    }

    /*  Return the entry that has the members of a node, or nothing.

        `entryOf` can give the page of the class template for a specialization of the
        project, which has other members. The result is nothing then.
    */
    Optional<tagfile::EntryIndex>
    entryIn(Node const& node) const;
};

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_CORPUS_UNIONLOOKUPOPERATIONS_HPP
