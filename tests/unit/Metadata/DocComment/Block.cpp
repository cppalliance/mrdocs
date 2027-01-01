//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Metadata/DocComment/Block.hpp>
#include <test_suite/test_suite.hpp>
#include <type_traits>

namespace mrdocs::doc {
namespace {

struct BlockTest
{
    void
    test_visit_definition_list()
    {
        DefinitionListBlock const list;
        Block const& block = list;
        bool const visitedAsList = visit(block, []<class T>(T const&) -> bool
        {
            return std::is_same_v<T, DefinitionListBlock>;
        });
        BOOST_TEST(visitedAsList);
        BOOST_TEST(block.isDefinitionList());
    }

    void
    run()
    {
        test_visit_definition_list();
    }
};

} // (anon)

TEST_SUITE(BlockTest, "clang.mrdocs.Metadata.DocComment.Block");

} // mrdocs::doc
