//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Support/detail/PointerAccessor.hpp>
#include <test_suite/test_suite.hpp>
#include <string>
#include <vector>

namespace mrdocs::detail {

namespace {

struct PointerAccessorTest
{
    static_assert(PointerAccessor<std::string>::writable);
    static_assert(!PointerAccessor<std::string const>::writable);

    // A write changes the value itself
    static void
    testReadAndWrite()
    {
        std::string text = "a";
        PointerAccessor<std::string> const accessor(&text);
        BOOST_TEST(accessor.read() == &text);
        accessor.write([](std::string& value) { value = "b"; });
        BOOST_TEST(text == "b");
    }

    // A child has the address that the function returns, and the child of a
    // missing value is missing
    static void
    testChild()
    {
        std::vector<std::string> names = {"a"};
        auto const first = [](auto& values)
        {
            return values.empty() ? nullptr : &values[0];
        };
        PointerAccessor<std::vector<std::string>> const parent(&names);
        BOOST_TEST(makeChildAccessor(parent, first).read() == &names[0]);
        names.clear();
        BOOST_TEST(makeChildAccessor(parent, first).read() == nullptr);
        PointerAccessor<std::vector<std::string>> const missing(nullptr);
        BOOST_TEST(makeChildAccessor(missing, first).read() == nullptr);
    }

    void
    run()
    {
        testReadAndWrite();
        testChild();
    }
};

} // (anon)

TEST_SUITE(
    PointerAccessorTest,
    "clang.mrdocs.Support.detail.PointerAccessor");

} // mrdocs::detail
