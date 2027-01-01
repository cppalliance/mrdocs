//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../TestProject.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <vector>

namespace mrdocs {

struct ASTVisitorTest
{
    // The names in a signature have the ID of the template that the arguments
    // select
    void
    testSpecializationInSignature()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class T> struct box {};\n"
            "template <class T> struct box<T*> {};\n"
            "template <class T> struct box<T const*> {};\n"
            "template <> struct box<char> {};\n"
            "template <class T>\n"
            "void f(box<int>, box<int*>, box<int const*>, box<char>, box<T>);\n");
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        SymbolID const primary = params[0].Type->namedSymbol();
        SymbolID const pointer = params[1].Type->namedSymbol();
        SymbolID const constPointer = params[2].Type->namedSymbol();
        SymbolID const explicitOne = params[3].Type->namedSymbol();
        SymbolID const dependent = params[4].Type->namedSymbol();
        auto const arguments = [&](SymbolID const& id)
        {
            return corpus.get<RecordSymbol>(id).value().Template.value().Args.size();
        };
        BOOST_TEST_EQ(arguments(primary), 0u);
        BOOST_TEST_EQ(arguments(pointer), 1u);
        BOOST_TEST_EQ(arguments(constPointer), 1u);
        BOOST_TEST_EQ(arguments(explicitOne), 1u);
        BOOST_TEST(pointer != constPointer);
        BOOST_TEST(pointer != explicitOne);
        BOOST_TEST(constPointer != explicitOne);
        // The arguments of a dependent name select no specialization
        BOOST_TEST(dependent == primary);
    }

    // A pack given to a parameter without one matches only when nothing else does
    //
    // `V` has a parameter pack and the parameter `C` has none, so C++ picks the
    // primary template for `box<V<int>>`.
    void
    testPackMatchInSignature()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class...> struct V {};\n"
            "template <class T> struct box {};\n"
            "template <template <class> class C, class T>\n"
            "struct box<C<T>> {};\n"
            "void f(box<V<int>>, box<int>);\n");
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        SymbolID const primary = params[1].Type->namedSymbol();
        BOOST_TEST(corpus.exists(primary));
        BOOST_TEST(params[0].Type->namedSymbol() == primary);
    }

    // The variable makes Clang instantiate `made<V<int>>`, so the answer is the
    // one of Clang
    void
    testPackMatchOfInstantiation()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class...> struct V {};\n"
            "template <class T> struct made {};\n"
            "template <template <class> class C, class T>\n"
            "struct made<C<T>> {};\n"
            "made<V<int>> variable;\n"
            "void f(made<V<int>>, made<int>);\n");
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        SymbolID const primary = params[1].Type->namedSymbol();
        BOOST_TEST(corpus.exists(primary));
        BOOST_TEST(params[0].Type->namedSymbol() == primary);
    }

    // Only `two<C<T...>>` matches two arguments
    void
    testPackSpecializationInSignature()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class...> struct V {};\n"
            "template <class T> struct two {};\n"
            "template <template <class...> class C, class... T>\n"
            "struct two<C<T...>> {};\n"
            "template <template <class> class C, class T>\n"
            "struct two<C<T>> {};\n"
            "void f(two<V<int>>, two<V<int, int>>, two<int>);\n");
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        SymbolID const ofOne = params[0].Type->namedSymbol();
        SymbolID const ofTwo = params[1].Type->namedSymbol();
        SymbolID const primary = params[2].Type->namedSymbol();
        BOOST_TEST(corpus.exists(ofOne));
        BOOST_TEST(ofOne == ofTwo);
        BOOST_TEST(ofOne != primary);
    }

    // A member template of an instantiation has the ID of the specialization
    // that the class template declares
    void
    testMemberSpecializationInSignature()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class A> struct out {\n"
            "    template <class T> struct box {};\n"
            "    template <class T> struct box<T*> {};\n"
            "};\n"
            "void f(out<int>::box<char>, out<int>::box<char*>,\n"
            "    out<long>::box<int*>);\n");
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        SymbolID const primary = params[0].Type->namedSymbol();
        SymbolID const pointer = params[1].Type->namedSymbol();
        SymbolID const otherPointer = params[2].Type->namedSymbol();
        BOOST_TEST(corpus.exists(pointer));
        BOOST_TEST(pointer == otherPointer);
        BOOST_TEST(pointer != primary);
    }

    void
    run()
    {
        testSpecializationInSignature();
        testPackMatchInSignature();
        testPackMatchOfInstantiation();
        testPackSpecializationInSignature();
        testMemberSpecializationInSignature();
    }
};

TEST_SUITE(ASTVisitorTest, "clang.mrdocs.AST.ASTVisitor");

} // mrdocs
