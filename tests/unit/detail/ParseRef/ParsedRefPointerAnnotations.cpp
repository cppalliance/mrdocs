//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefPointerAnnotations.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefPointerAnnotations_test
{

using Rule = detail::ParsedRefPointerAnnotations;

void
testWholeText()
{
    for (std::string_view const text:
         {"", "__restrict", " __restrict__", "restrict", "_Nonnull",
          "_Nullable __restrict", "_Null_unspecified"})
    {
        Expected<Rule> const read = parse<Rule>(text);
        BOOST_TEST(read.has_value());
    }
}

void
testLeftover()
{
    checkStop<Rule>("__restrict x", 10, "trailing characters");
    checkStop<Rule>("restricted", 0, "trailing characters");
}

void
run()
{
    testWholeText();
    testLeftover();
}

};

TEST_SUITE(
    ParsedRefPointerAnnotations_test,
    "clang.mrdocs.ParseRef.PointerAnnotations");

} // mrdocs
