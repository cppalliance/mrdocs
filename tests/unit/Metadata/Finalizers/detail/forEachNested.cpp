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
#include <mrdocs/Metadata/Finalizers/detail/forEachNested.hpp>
#include <mrdocs/ADT/Overload.hpp>
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <string>
#include <vector>

namespace mrdocs::detail {

struct ForEachNestedTest
{
    // The search stops at a `Wanted`, so `box<int>` and `char` are not given
    void
    testStopsAtWanted()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class T> struct box {};\n"
            "using callback = box<int> (*)(char);\n");
        Symbol const& callback = corpus.lookup("callback").value();
        PointerType const& pointer = callback.asTypedef().Type->asPointer();
        std::vector<std::string> names;
        auto const addName = [&](Polymorphic<Type> const& nested)
        {
            names.push_back(toString(*nested));
        };
        forEachNested<Polymorphic<Type>>(pointer, addName);
        BOOST_TEST((names == std::vector<std::string>{"box<int>(char)"}));
        names.clear();
        forEachNested<Polymorphic<Type>>(
            pointer.PointeeType->asFunction(), addName);
        BOOST_TEST((names == std::vector<std::string>{"box<int>", "char"}));
    }

    // The members of a function include a range, a `Polymorphic` and an
    // `Optional`, such as `Params`, `ReturnType` and `Template`
    void
    testMembersOfFunction()
    {
        Corpus const corpus = buildTestCorpus(
            "struct A; struct B; struct C;\n"
            "template <class T> struct box;\n"
            "template <class T, A* P> B* f(box<C>);\n");
        FunctionSymbol const& f = corpus.lookup("f").value().asFunction();
        std::vector<SymbolID> ids;
        forEachNested<SymbolID>(
            f, [&](SymbolID const& id) { ids.push_back(id); });
        for (std::string const name : {"A", "B", "C", "box", "f"})
        {
            SymbolID const& id = corpus.lookup(name).value().id;
            BOOST_TEST(std::ranges::find(ids, id) != ids.end());
        }
    }

    void
    testSeveralWanted()
    {
        Corpus const corpus = buildTestCorpus(
            "/// A function.\n"
            "void f(int);\n");
        Symbol const& f = corpus.lookup("f").value();
        int docs = 0;
        int types = 0;
        forEachNested<DocComment, Polymorphic<Type>>(f.asFunction(), Overload{
            [&](DocComment const&) { ++docs; },
            [&](Polymorphic<Type> const&) { ++types; }});
        BOOST_TEST_EQ(docs, 1);
        BOOST_TEST_EQ(types, 2);
    }

    void
    testChange()
    {
        FunctionSymbol f(SymbolID::createFromString("f"));
        f.Params.resize(2);
        forEachNested<Polymorphic<Type>>(f, [](Polymorphic<Type>& type)
        {
            type->IsConst = true;
        });
        BOOST_TEST(f.ReturnType->IsConst);
        BOOST_TEST(f.Params[0].Type->IsConst);
        BOOST_TEST(f.Params[1].Type->IsConst);
    }


    void
    run()
    {
        testStopsAtWanted();
        testMembersOfFunction();
        testSeveralWanted();
        testChange();
    }
};

TEST_SUITE(
    ForEachNestedTest,
    "clang.mrdocs.Metadata.Finalizers.detail.forEachNested");

} // mrdocs::detail
