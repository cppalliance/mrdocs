
//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>

namespace mrdocs {
namespace detail {

/** Return the object that scripts read and change a corpus through.

    Converting a `Corpus&` with `dom::valueFrom` gives this object, and that
    conversion documents its keys.

    A run has one of these objects for all its transforms, so a script can
    keep `ctx.corpus` and use it in the next transform:

    @code{.cpp}
    dom::Object const object = makeCorpusObject(corpus);
    runScript(object);
    changeInCpp(corpus);
    updateCorpusObjectIndices(object);
    runScript(object);
    @endcode

    @param corpus The corpus, which must outlive the object.
*/
dom::Object
makeCorpusObject(Corpus& corpus);

/** Return the object that templates and generators read a corpus through.

    @param corpus The corpus, which must outlive the object and must not change
    during a loop over it.
*/
dom::Object
makeCorpusObject(Corpus const& corpus);

/** Make the order of the loops of an object again, from its corpus.

    The object keeps the address of each symbol, so call this function after
    C++ code adds or deletes symbols. It also frees the symbols that scripts
    deleted, so call it after each script that changes the corpus.

    No loop over the object may be running.

    @param corpusObject An object that `makeCorpusObject` returned for a
    `Corpus&`.
*/
void
updateCorpusObjectIndices(dom::Object const& corpusObject);

} // detail
} // mrdocs

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_HPP
