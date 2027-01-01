//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_SORTMEMBERSFINALIZER_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_SORTMEMBERSFINALIZER_HPP

#include <mrdocs/Corpus.hpp>

namespace mrdocs {

/** Finalizes a set of Info.

    This removes any references to SymbolIDs
    which do not exist.

    References which should always be valid
    are not checked.
*/
class SortMembersFinalizer
{
    Corpus& corpus_;
    Config const& config_;

public:
    SortMembersFinalizer(Corpus& corpus, Config const& config)
        : corpus_(corpus)
        , config_(config)
    {}

    /** Order the constants of every enum, and sort the member lists.

        The member lists are those reached from the global namespace.

        # Complexity
        O(s + n log n), where s is the number of symbols of the corpus and
        n the number of members ordered.
    */
    void
    build()
    {
        // The IDs first: a change to a symbol invalidates the iterators
        std::vector<SymbolID> enums;
        for (Symbol const& I : corpus_)
        {
            if (I.isEnum())
            {
                enums.push_back(I.id);
            }
        }
        for (SymbolID const& id : enums)
        {
            orderConstants(*corpus_.get<EnumSymbol>(id));
        }

        Optional<Symbol const&> globalPtr = corpus_.get(SymbolID::global);
        MRDOCS_CHECK_OR(globalPtr);
        MRDOCS_ASSERT(globalPtr->isNamespace());
        operator()(globalPtr->asNamespace());
    }

    void
    operator()(NamespaceSymbol const& I);

    void
    operator()(RecordSymbol const& I);

    void
    operator()(OverloadsSymbol const& I);

    void
    operator()(Symbol const&) {}

private:
    void
    sortMembers(std::vector<SymbolID>& ids);

    void
    sortMembers(RecordInterface& I);

    void
    sortMembers(RecordTranche& I);

    void
    sortMembers(NamespaceTranche& I);

    void
    sortNamespaceMembers(std::vector<SymbolID>& id);

    void
    sortRecordMembers(std::vector<SymbolID>& id);

    void
    sortOverloadMembers(std::vector<SymbolID>& id);

    /** Put the constants of an enum in the order of their positions.

        With `enum class E { a, b, c };` seen by translation units that
        define different conditional constants, the merged list can be
        `a, c, b`, and it is stored as `a, b, c`, by line and then column.

        The list is left as it is when a constant has no location, when the
        constants are in more than one file, or when two share a position,
        as the ones a single macro invocation writes do. The positions
        then say nothing about the declaration order.

        The merged order depends on which translation unit comes first.

        @param E The enum of the corpus.
    */
    void
    orderConstants(EnumSymbol const& E);
};

} // mrdocs

#endif // MRDOCS_LIB_METADATA_FINALIZERS_SORTMEMBERSFINALIZER_HPP
