//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../TestProject.hpp"
#include <mrdocs/Metadata/Finalizers/detail/aliasedNamespace.hpp>
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>

namespace mrdocs::detail {

struct AliasedNamespaceTest
{
    void
    testAliasOfAlias()
    {
        Corpus const corpus = buildTestCorpus(
            "namespace lib { namespace v2 { void f(); } }\n"
            "namespace a = lib::v2;\n"
            "namespace b = a;\n");
        SymbolID const& v2 = corpus.lookup("lib::v2").value().id;
        for (Symbol const& symbol : corpus)
        {
            MRDOCS_CHECK_OR_CONTINUE(symbol.isNamespaceAlias());
            BOOST_TEST(
                aliasedNamespace(corpus, symbol.asNamespaceAlias()) == v2);
        }
    }

    // The corpus of `self` has the alias that names itself
    void
    testCycle()
    {
        Corpus const corpus = buildTestCorpus(
            "namespace o { void f(); }\n"
            "namespace self = o;\n"
            "namespace self = self;\n");
        int aliases = 0;
        for (Symbol const& symbol : corpus)
        {
            MRDOCS_CHECK_OR_CONTINUE(symbol.isNamespaceAlias());
            ++aliases;
            SymbolID const id =
                aliasedNamespace(corpus, symbol.asNamespaceAlias());
            BOOST_TEST(corpus.exists(id));
        }
        BOOST_TEST_EQ(aliases, 1);
    }


    void
    run()
    {
        testAliasOfAlias();
        testCycle();
    }
};

TEST_SUITE(
    AliasedNamespaceTest,
    "clang.mrdocs.Metadata.Finalizers.detail.aliasedNamespace");

} // mrdocs::detail
