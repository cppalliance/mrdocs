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
#include <mrdocs/Metadata/Finalizers/detail/replaceAliases.hpp>
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <string>
#include <string_view>

namespace mrdocs::detail {

struct ReplaceAliasesTest
{
    // Check the text of a type before and after its aliases are replaced
    void
    testTypes()
    {
        struct Case
        {
            std::string_view type;
            std::string_view expected;
        };
        static constexpr Case cases[] = {
            {"int", "int"},
            {"I", "int"},
            {"J const", "const int"},
            {"boxed<I> (*)(I)", "box<int>(*)(int)"},
            {"P<I> const", "int* const"},
            // A reference has no `const`, and the one of an array is of its
            // elements
            {"R const", "int&"},
            {"A const", "const int[2]"},
            // The corpus has no type for these with the arguments
            {"member<c>", "member<c>"},
            {"sized<int>", "sized<int>"},
            {"computed<int>", "computed<int>"},
            {"checked<int>*", "checked<int>*"},
            // The name of the parameter is only a part of `Total`
            {"total<int>", "box<int>[3]"},
            {"unrelated<int>", "box<decltype(Total)>"},
            {"unnamed<int>", "int[3]"},
            // The type does not have the parameter that has no type argument
            {"plain<int, char>", "c"},
            {"fixed<3>", "box<int>"},
            {"defaulted<c>", "box<c>"},
            {"all<int>", "all<int>"},
            {"sizedBy<3>", "sizedBy<3>"},
            {"second<c>", "second<c>"},
            // The parameter has the name of the class
            {"sameName<int>", "box<int>"}};
        for (Case const& c : cases)
        {
            Corpus const corpus = buildTestCorpus(
                "using I = int;\n"
                "using J = I;\n"
                "using R = int&;\n"
                "using A = int[2];\n"
                "constexpr int Total = 3;\n"
                "struct c { using type = int; };\n"
                "template <class T> struct box {};\n"
                "template <class T> using boxed = box<T>;\n"
                "template <class T> using P = T*;\n"
                "template <class T> using member = typename T::type;\n"
                "template <class T> using sized = int[sizeof(T)];\n"
                "template <class T> using computed = decltype(T());\n"
                "template <class T> using checked =\n"
                "    void() noexcept(sizeof(T) == 1);\n"
                "template <class T> using total = box<T>[Total];\n"
                "template <class T> using unrelated = box<decltype(Total)>;\n"
                "template <class> using unnamed = int[Total];\n"
                "template <class... T> struct list {};\n"
                "template <class... T> using plain = c;\n"
                "template <int N> using fixed = box<int>;\n"
                "template <class T, class U = int> using defaulted = box<T>;\n"
                "template <class... T> using all = list<T...>;\n"
                "template <int N> using sizedBy = int[N];\n"
                "template <class T, class U = int> using second = box<U>;\n"
                "template <class box> using sameName = ::box<box>;\n"
                "using x = " + std::string(c.type) + ";\n");
            Polymorphic<Type> type =
                corpus.lookup("x").value().asTypedef().Type;
            replaceAliases(corpus, type);
            BOOST_TEST_EQ(toString(*type), c.expected);
        }
    }

    // Two source files can declare `I` and `J` the other way around, and in
    // the corpus each one can then be inside the type of the other
    void
    testAliasesInsideEachOther()
    {
        Corpus corpus = buildTestCorpus(
            "template <class T> struct box {};\n"
            "using I = int;\n"
            "using J = box<I>;\n"
            "using boxOfJ = box<J>;\n");
        Polymorphic<Type> type = corpus.lookup("J").value().asTypedef().Type;
        SymbolID const i = corpus.lookup("I").value().id;
        Polymorphic<Type> const boxOfJ =
            corpus.lookup("boxOfJ").value().asTypedef().Type;
        corpus.modify<TypedefSymbol>(i, [&](TypedefSymbol& alias)
        {
            alias.Type = boxOfJ;
        });
        replaceAliases(corpus, type);
        BOOST_TEST_EQ(toString(*type), "box<box<box<I>>>");
    }

    void
    run()
    {
        testTypes();
        testAliasesInsideEachOther();
    }
};

TEST_SUITE(
    ReplaceAliasesTest,
    "clang.mrdocs.Metadata.Finalizers.detail.replaceAliases");

} // mrdocs::detail
