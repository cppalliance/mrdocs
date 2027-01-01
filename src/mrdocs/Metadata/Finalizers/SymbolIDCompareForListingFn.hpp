//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_SYMBOLIDCOMPAREFORLISTINGFN_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_SYMBOLIDCOMPAREFORLISTINGFN_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <compare>

namespace mrdocs {

/** Whether the symbol of one ID is listed before the symbol of another.

    The lists of members in a symbol hold IDs, so this gives the order of
    `compareForListing` to an algorithm that sorts one of them. An ID that
    is not in the corpus goes last.
*/
struct SymbolIDCompareForListingFn
{
    Corpus const& corpus_;
    Config const& config_;

    bool
    operator()(SymbolID const& lhsId, SymbolID const& rhsId) const
    {
        Optional<Symbol const&> lhs = corpus_.get(lhsId);
        MRDOCS_CHECK_OR(lhs, false);
        Optional<Symbol const&> rhs = corpus_.get(rhsId);
        MRDOCS_CHECK_OR(rhs, true);
        return std::is_lt(compareForListing(*lhs, *rhs, config_, corpus_));
    }
};

} // mrdocs

#endif // MRDOCS_LIB_METADATA_FINALIZERS_SYMBOLIDCOMPAREFORLISTINGFN_HPP
