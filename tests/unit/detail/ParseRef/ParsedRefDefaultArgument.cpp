//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../src/mrdocs/detail/ParseRef/ParsedRefDefaultArgument.hpp"
#include "CheckStop.hpp"
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string_view>

namespace mrdocs {

struct ParsedRefDefaultArgument_test
{

using Rule = detail::ParsedRefDefaultArgument;

void
testLeftover()
{
    checkStop<Rule>("= 0)", 3, "trailing characters");
    checkStop<Rule>("= std::pair<int, int>(), int b)", 23, "trailing characters");
    checkStop<Rule>("= ',')", 5, "trailing characters");
    checkStop<Rule>("= i<n)", 5, "trailing characters");
    checkStop<Rule>("= i<-1)", 6, "trailing characters");
    checkStop<Rule>("= i<n, std::map<int, int> m)", 5, "trailing characters");
}

void
testFailure()
{
    checkStop<Rule>("= )", 2, "");
    checkStop<Rule>("== 0)", 1, "");
    checkStop<Rule>("= (1", 2, "");
}

void
run()
{
    testLeftover();
    testFailure();
}

};

TEST_SUITE(
    ParsedRefDefaultArgument_test,
    "clang.mrdocs.ParseRef.DefaultArgument");

} // mrdocs
