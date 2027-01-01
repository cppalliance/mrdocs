//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../Support/Proxy.hpp"
#include "../../Support/Proxy/ObjectProxy.hpp"
#include "CorpusObject/CorpusProxyAdapter.hpp"
#include <mrdocs/detail/Corpus/CorpusObject.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <memory>

namespace mrdocs {
namespace detail {

namespace {

using MutableCorpusObject = ObjectProxy<CorpusProxyAdapter<Corpus>>;
using ConstantCorpusObject = ObjectProxy<CorpusProxyAdapter<Corpus const>>;

/*  Return the adapter of an object that `makeCorpusObject` made.
*/
template <class Impl>
auto const&
adapterOf(dom::Object const& corpusObject)
{
    auto const* const impl =
        dynamic_cast<Impl const*>(corpusObject.impl().get());
    MRDOCS_ASSERT(impl);
    return impl->adapter();
}

// The state of an object that nobody invalidates, so the error is never seen
std::shared_ptr<ProxyState>
makeOwnState()
{
    return std::make_shared<ProxyState>("this corpus is not valid");
}

} // (anon)

dom::Object
makeCorpusObject(Corpus& corpus)
{
    return makeCorpusObject(corpus, makeOwnState());
}

dom::Object
makeCorpusObject(Corpus const& corpus)
{
    return makeCorpusObject(corpus, makeOwnState());
}

// Create a DOM object representing the corpus
// The state of the proxy is shared with subelements representing
// proxies to submembers of the corpus.
// Invalidating the state invalidates all of these proxies.
dom::Object
makeCorpusObject(
    Corpus& corpus, std::shared_ptr<ProxyState> const& state)
{
    return dom::newObject<MutableCorpusObject>(
        CorpusProxyAdapter<Corpus>(corpus, state));
}

// Create a DOM object representing the corpus
// The state of the proxy is shared with subelements representing
// proxies to submembers of the corpus.
// Invalidating the state invalidates all of these proxies.
dom::Object
makeCorpusObject(
    Corpus const& corpus, std::shared_ptr<ProxyState> const& state)
{
    return dom::newObject<ConstantCorpusObject>(
        CorpusProxyAdapter<Corpus const>(corpus, state));
}

// Update the indices of a corpus object after the corpus changed
// This is needed because the corpus object caches the indices of its keys
// and the corpus changed, so the cached indices are no longer valid
// if the corpus is accessed without the proxy and the indices are not updated.
// Not updating the indices could lead to segmentation faults.
void
updateCorpusObjectIndices(dom::Object const& corpusObject)
{
    adapterOf<MutableCorpusObject>(corpusObject).updateIndices();
}

// Invalidate a corpus object by setting the state of its proxy to invalid
// This makes the object and all its subobjects invalid for scripts
// and generators, so they throw when accessed.
void
invalidateCorpusObject(dom::Object const& corpusObject)
{
    if (dynamic_cast<MutableCorpusObject*>(corpusObject.impl().get()))
    {
        adapterOf<MutableCorpusObject>(corpusObject).invalidate();
    }
    else
    {
        adapterOf<ConstantCorpusObject>(corpusObject).invalidate();
    }
}

} // detail
} // mrdocs
