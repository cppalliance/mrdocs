//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/CorpusObject/ChildAccessor.hpp>
#include <mrdocs/detail/Corpus/CorpusObject/DynamicAccessor.hpp>
#include <test_suite/test_suite.hpp>
#include <concepts>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace mrdocs {
namespace {

struct Parameter
{
    std::string name;
};

struct Callable
{
    std::vector<Parameter> params;
};

/*  Finds the first function of a vector, wherever it is now, and counts the writes.
*/
struct FirstCallableAccessor
{
    std::vector<Callable>* functions;
    int* writes;

    Callable const*
    read() const
    {
        return functions->empty() ? nullptr : &functions->front();
    }

    void
    write(std::invocable<Callable&> auto const& change) const
    {
        if (functions->empty())
        {
            throw std::runtime_error("no function");
        }
        change(functions->front());
        ++*writes;
    }
};

/*  A class that a `DynamicAccessor` cannot hold, since it has no `write`.
*/
struct ReadOnlyAccessor
{
    Callable const* read() const;
};

static_assert(detail::accessor_of<FirstCallableAccessor, Callable>);
static_assert(!detail::accessor_of<FirstCallableAccessor, Parameter>);
static_assert(!detail::accessor_of<ReadOnlyAccessor, Callable>);

/*  A vector with the function `f(a)`, and accessors of it, its parameter and the name.
*/
struct Accessors
{
    std::vector<Callable> functions = {{{{"a"}}}};
    int writes = 0;

    detail::DynamicAccessor<Callable> const function{
        FirstCallableAccessor{&functions, &writes}};
    detail::DynamicAccessor<Parameter> const param = makeChildAccessor(
        function,
        [](auto& parent)
        {
            return parent.params.empty() ? nullptr : &parent.params[0];
        });
    detail::DynamicAccessor<std::string> const name = makeChildAccessor(
        param, [](auto& parent) { return &parent.name; });
};

} // (anon)

struct DynamicAccessorTest
{
    // The value and its children have new addresses after the vectors grow
    void
    testMovedValues()
    {
        Accessors a;
        BOOST_TEST(*a.name.read() == "a");
        Parameter const* const before = a.param.read();
        a.functions.resize(100);
        a.functions[0].params.resize(100);
        BOOST_TEST(a.param.read() == &a.functions[0].params[0]);
        BOOST_TEST(a.param.read() != before);
        BOOST_TEST(*a.name.read() == "a");
    }

    // A write to a child goes through the write of the first accessor, once
    void
    testWriteOfChild()
    {
        Accessors a;
        a.functions.resize(100);
        a.name.write([](std::string& text) { text = "x"; });
        BOOST_TEST(a.functions[0].params[0].name == "x");
        BOOST_TEST(a.writes == 1);
    }

    void
    testMissingValues()
    {
        Accessors a;
        a.functions[0].params.clear();
        BOOST_TEST(a.function.read());
        BOOST_TEST(!a.param.read());
        BOOST_TEST(!a.name.read());
        BOOST_TEST_THROWS(
            a.name.write([](std::string&) {}), std::runtime_error);

        a.functions.clear();
        BOOST_TEST(!a.function.read());
        BOOST_TEST(!a.name.read());
        BOOST_TEST_THROWS(
            a.name.write([](std::string&) {}), std::runtime_error);
        BOOST_TEST(a.writes == 0);
    }

    void
    run()
    {
        testMovedValues();
        testWriteOfChild();
        testMissingValues();
    }
};

TEST_SUITE(
    DynamicAccessorTest,
    "mrdocs.detail.Corpus.CorpusObject.DynamicAccessor");

} // mrdocs
