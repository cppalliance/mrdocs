//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/polyfill/expected.hpp>
#include <test_suite/test_suite.hpp>
#include <string>
#include <string_view>

namespace mrdocs::polyfill {

struct ExpectedReferenceTest
{
    // An object with a search that returns a reference to its member
    struct Table
    {
        int value = 7;

        expected<int const&, std::string>
        lookup(std::string_view const name) const
        {
            if (name != "value")
            {
                return unexpected<std::string>("not found");
            }
            return value;
        }
    };

    // The reference is to the table and not to the `expected`, so it stays
    // valid, and the compilers build this function without a warning.
    void
    testValueOfTemporary()
    {
        Table const table;
        int const& value = table.lookup("value").value();
        BOOST_TEST(&value == &table.value);
        BOOST_TEST_NOT(table.lookup("other").has_value());
    }

    void
    run()
    {
        testValueOfTemporary();
    }
};

TEST_SUITE(ExpectedReferenceTest, "mrdocs.polyfill.expected");

} // mrdocs::polyfill
