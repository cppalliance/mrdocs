//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_METADATA_FINALIZERS_INLINEMEMBERSFINALIZER_HPP
#define MRDOCS_LIB_METADATA_FINALIZERS_INLINEMEMBERSFINALIZER_HPP

#include <mrdocs/Corpus.hpp>

namespace mrdocs {

/** Copies the members of inline namespaces into the namespace around them.

    This is what the `copy` setting of `inline-namespace-members` does: a
    member of an inline namespace is a member of the namespace around it as
    well, so the namespace around it lists it and a reference names it with
    or without the inline namespace in the name. The two other settings are
    `move`, which moves the members into the namespace around them instead
    of copying them, and `keep`, which leaves them in the inline namespace
    alone.

    The pass runs after the finalizers that form the members and the
    overload sets, so the ids it copies are the final ones: the overload set
    of a function, not one of its overloads.

    # Example
    @code{.cpp}
    namespace lib { inline namespace v3 { struct widget {}; } }
    @endcode
    With `inline-namespace-members: copy`:
    @code{.cpp}
    Expected<Symbol const&> const shortName = corpus.lookup("lib::widget");
    Expected<Symbol const&> const fullName = corpus.lookup("lib::v3::widget");
    assert(shortName->id == fullName->id);
    @endcode
    `lib` lists `v3` and also `widget`, with a link to the page of
    `lib::v3::widget`.
*/
class InlineMembersFinalizer
{
    // The corpus to process the namespaces of, not owned. `build` reads
    // the global namespace from it with `corpus_.get(SymbolID::global)`,
    // and `operator()` reads the namespace of each id in
    // `I.Members.Namespaces` with `corpus_.get(id)`. For the library of
    // the class comment, that is the corpus where the global
    // namespace holds `lib`, which holds `v3`, which holds `widget`.
    Corpus& corpus_;

    // The id of every namespace this pass has completed, so that
    // `operator()` returns at once for one it holds. Once the pass is done
    // with a library where the global namespace holds `lib`, which holds `v1`,
    // `v2` and the inline `v3`, which holds the inline `nested`, it holds
    // the ids of the
    // global namespace, `lib`, `v1`, `v2`, `v3` and `nested`. The guard
    // keeps a namespace from being processed twice, which would append the
    // members of its inline namespaces to it a second time. The copies this
    // pass makes leave the id of `nested` in the member lists of both `v3`
    // and `lib`, so a namespace named by more than one list is the case it
    // covers.
    std::unordered_set<SymbolID> finalized_;

public:
    // Bind the pass to the corpus it copies the members in.
    explicit
    InlineMembersFinalizer(Corpus& corpus) noexcept
        : corpus_(corpus)
    {}

    /** Process the global namespace and, through it, every namespace.

        Each namespace is visited once. It does nothing when the corpus has no
        global namespace.
    */
    void
    build()
    {
        Optional<Symbol const&> info = corpus_.get(SymbolID::global);
        MRDOCS_CHECK_OR(info);
        MRDOCS_ASSERT(info->isNamespace());
        operator()(info->asNamespace());
    }

private:
    /*  Append the members of each inline namespace of `I` to `I`.

        Sub-namespaces are processed first, so an inline namespace inside
        another already holds what it received when it is copied from. Each
        list of `Members` of an inline namespace (records, functions,
        namespaces and so on) is appended to the list of the same kind in
        `I`. The inline namespaces stay members of `I` too.

        The inline namespaces are collected before the appends start,
        because an append adds members to `I` itself, and an inline
        namespace read again after that would contribute its members twice.
        A namespace with an id already in `finalized_` is not processed.

        # Example
        @code{.cpp}
        namespace lib {
        namespace v1 {}
        inline namespace v3 {
        struct widget {};
        inline namespace nested { struct x {}; }
        }
        }
        @endcode
        The call on `lib`:

        1. Calls itself on `v1` and `v3`. The call on `v3` appends the `x` of
           `nested` to the records of `v3`.
        2. Appends the records of `v3`, `widget` and `x`, to those of `lib`, and
           the namespace `nested` to its namespaces, which become `v1`, `v3` and
           `nested`.

        # Complexity
        O(s + k) expected, where s is the number of sub-namespaces of `I`
        and k the number of ids in all the member lists of its inline
        namespaces: each sub-namespace is one lookup in the corpus, and each
        id is appended once. The worst case is the same, apart from the cost
        of a hash lookup when ids collide.
    */
    void
    operator()(NamespaceSymbol const& I);
};

} // mrdocs

#endif // MRDOCS_LIB_METADATA_FINALIZERS_INLINEMEMBERSFINALIZER_HPP
