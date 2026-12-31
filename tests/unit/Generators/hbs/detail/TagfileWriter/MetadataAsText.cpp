//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../../../TestProject.hpp"
#include <mrdocs/Generators/hbs/detail/TagfileWriter/MetadataAsText.hpp>
#include <mrdocs/Metadata.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::detail {

struct MetadataAsTextTest
{
    void
    testTemplateParameter()
    {
        Corpus const corpus = buildTestCorpus(
            "template <class T> concept always = true;\n"
            "template <class T> struct box {};\n"
            "template <class T, typename C = char, int V = 0,\n"
            "    typename T::type W = 0, template <class> class X = box,\n"
            "    always... Ts>\n"
            "struct many {};\n");
        std::vector<Polymorphic<TParam>> const& params =
            corpus.lookup("many").value().asRecord().Template->Params;
        static constexpr std::string_view expected[] = {
            "class T", "typename C", "int V", "typename T::type W",
            "template<> class X", "always... Ts"};
        BOOST_TEST_EQ(params.size(), std::size(expected));
        MRDOCS_CHECK_OR(params.size() == std::size(expected));
        for (std::size_t i = 0; i < params.size(); ++i)
        {
            BOOST_TEST_EQ(
                templateParameterAsText(*params[i], params), expected[i]);
        }
    }

    void
    testFunctionParameters()
    {
        Corpus const corpus = buildTestCorpus(
            "struct widget {\n"
            "    void resize(int width, int height) noexcept;\n"
            "    int area(this widget const& self);\n"
            "    bool operator==(widget const&) const&;\n"
            "    void take() &&;\n"
            "    void log(char const* format, ...) volatile;\n"
            "};\n"
            "void any(...);\n");
        BOOST_TEST_EQ(
            functionParametersAsText(
                corpus.lookup("widget::resize").value().asFunction()),
            "(int width, int height) noexcept");
        BOOST_TEST_EQ(
            functionParametersAsText(
                corpus.lookup("widget::area").value().asFunction()),
            "(this const widget& self)");
        BOOST_TEST_EQ(
            functionParametersAsText(
                corpus.lookup("widget::operator==").value().asFunction()),
            "(const widget& rhs) const &");
        BOOST_TEST_EQ(
            functionParametersAsText(
                corpus.lookup("widget::take").value().asFunction()),
            "() &&");
        BOOST_TEST_EQ(
            functionParametersAsText(
                corpus.lookup("widget::log").value().asFunction()),
            "(const char* format, ...) volatile");
        BOOST_TEST_EQ(
            functionParametersAsText(corpus.lookup("any").value().asFunction()),
            "(...)");
    }

    void
    testBaseClass()
    {
        Corpus const corpus = buildTestCorpus(
            "namespace lib {\n"
            "struct base {};\n"
            "struct c { using type = base; };\n"
            "template <class T> struct box {};\n"
            "template <class T> using boxed = box<T>;\n"
            "template <class T> using member = typename T::type;\n"
            "using I = int;\n"
            "using base_alias = base;\n"
            "using box_alias = box<int> const;\n"
            "struct from_class : base {};\n"
            "struct from_box : box<int> {};\n"
            "struct from_alias : base_alias {};\n"
            "struct from_box_alias : box_alias {};\n"
            "struct from_alias_template : boxed<int> {};\n"
            "struct from_alias_argument : boxed<I> {};\n"
            "struct from_member : member<c> {};\n"
            "}\n");
        struct Case
        {
            std::string_view derived;
            std::string_view expected;
        };
        static constexpr Case cases[] = {
            {"lib::from_class", "lib::base"},
            {"lib::from_box", "lib::box<int>"},
            {"lib::from_alias", "lib::base"},
            {"lib::from_box_alias", "lib::box<int>"},
            {"lib::from_alias_template", "lib::boxed<int>"},
            {"lib::from_alias_argument", "lib::boxed<I>"},
            {"lib::from_member", "lib::member<c>"}};
        for (Case const& c : cases)
        {
            RecordSymbol const& derived =
                corpus.lookup(c.derived).value().asRecord();
            BOOST_TEST_EQ(derived.Bases.size(), 1u);
            MRDOCS_CHECK_OR_CONTINUE(derived.Bases.size() == 1);
            BOOST_TEST_EQ(baseClassAsText(corpus, derived.Bases[0]), c.expected);
        }
    }

    void
    testNamesWithTemplateArguments()
    {
        Corpus const corpus = buildTestCorpus(
            "namespace lib {\n"
            "template <class... T> struct list { struct inner {}; };\n"
            "template <> struct list<> { struct inner {}; };\n"
            "template <> struct list<int> { struct inner {}; };\n"
            "}\n");
        std::vector<std::string> names;
        for (Symbol const& symbol : corpus)
        {
            if (symbol.Name == "inner")
            {
                names.push_back(
                    qualifiedNameWithTemplateArguments(corpus, symbol));
            }
        }
        std::ranges::sort(names);
        std::vector<std::string> const expected = {
            "lib::list::inner", "lib::list<>::inner", "lib::list<int>::inner"};
        BOOST_TEST((names == expected));
        BOOST_TEST_EQ(
            qualifiedNameWithTemplateArguments(
                corpus, corpus.globalNamespace()), "");
    }

    void
    run()
    {
        testTemplateParameter();
        testFunctionParameters();
        testBaseClass();
        testNamesWithTemplateArguments();
    }
};

TEST_SUITE(
    MetadataAsTextTest,
    "clang.mrdocs.Generators.hbs.detail.TagfileWriter.MetadataAsText");

} // mrdocs::detail
