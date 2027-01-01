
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

#include "../../Support/Proxy.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>
#include <memory>

namespace mrdocs {
namespace detail {

/** Return the object that scripts read and change a corpus through.

    Nothing invalidates this object, so the corpus must outlive it.

    @param corpus The corpus.
*/
dom::Object
makeCorpusObject(Corpus& corpus);

/** Return the object that templates and generators read a corpus through.

    Nothing invalidates this object, so the corpus must outlive it.

    @param corpus The corpus, which must not change during a loop over the
    object.
*/
dom::Object
makeCorpusObject(Corpus const& corpus);

/** Return the object that scripts read and change a corpus through.

    Converting a `Corpus&` with `dom::valueFrom` gives this object, and that
    conversion documents its keys.

    A run has one of these objects for all its transforms, so a script can
    keep `ctx.corpus` and use it in the next transform:

    @code{.cpp}
    auto const state = std::make_shared<ProxyState>("the run has ended");
    dom::Object const object = makeCorpusObject(corpus, state);
    runScript(object);
    changeInCpp(corpus);
    updateCorpusObjectIndices(object);
    runScript(object);
    invalidateCorpusObject(object);
    @endcode

    @param corpus The corpus, which must be there while the state is valid.
    @param state The state that the object shares with its functions and its
    symbols. Two objects of a corpus are the same object for a script only when
    they share it.
*/
dom::Object
makeCorpusObject(
    Corpus& corpus, std::shared_ptr<ProxyState> const& state);

/** Return the object that generators read a corpus through.

    @param corpus The corpus, which must be there while the state is valid, and
    must not change during a loop over the object.
    @param state The state that the object shares with its functions and its
    symbols.
*/
dom::Object
makeCorpusObject(
    Corpus const& corpus, std::shared_ptr<ProxyState> const& state);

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

/** Invalidate the state of an object, and drop the keys that scripts added to it.

    Call it once the callbacks that use the object ended. A script can still
    hold the object, or anything else that shares the state:

    @code{.js}
    let kept;
    mrdocs.register_transform("t", (ctx) => { kept = ctx.corpus; });
    mrdocs.register_generator("g", (ctx) => { kept.size; });  // TypeError
    @endcode

    @param corpusObject An object that `makeCorpusObject` returned.
*/
void
invalidateCorpusObject(dom::Object const& corpusObject);

} // detail
} // mrdocs

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_HPP
