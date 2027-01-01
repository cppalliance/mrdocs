//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../Support/Proxy/ObjectProxy.hpp"
#include "CorpusObject/CorpusProxyAdapter.hpp"
#include <mrdocs/detail/Corpus/CorpusObject.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Error/Assert.hpp>

namespace mrdocs {
namespace detail {

namespace {

using MutableCorpusObject = ObjectProxy<CorpusProxyAdapter<Corpus>>;
using ConstantCorpusObject = ObjectProxy<CorpusProxyAdapter<Corpus const>>;

} // (anon)

dom::Object
makeCorpusObject(Corpus& corpus)
{
    return dom::newObject<MutableCorpusObject>(
        CorpusProxyAdapter<Corpus>(corpus));
}

dom::Object
makeCorpusObject(Corpus const& corpus)
{
    return dom::newObject<ConstantCorpusObject>(
        CorpusProxyAdapter<Corpus const>(corpus));
}

// Update the indices of a corpus object after the corpus changed
// This is needed because the corpus object caches the indices of its keys
// and the corpus changed, so the cached indices are out of date
// if the corpus is accessed without the proxy and the indices are not updated.
// Not updating the indices could lead to segmentation faults.
void
updateCorpusObjectIndices(dom::Object const& corpusObject)
{
    auto const* const impl = dynamic_cast<MutableCorpusObject const*>(
        corpusObject.impl().get());
    MRDOCS_ASSERT(impl);
    impl->adapter().updateIndices();
}

} // detail
} // mrdocs
