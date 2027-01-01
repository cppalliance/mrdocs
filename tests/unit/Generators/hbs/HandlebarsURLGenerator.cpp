//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "../../TestProject.hpp"
#include <mrdocs/Generators/hbs/HandlebarsURLGenerator.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Filesystem/Glob.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <test_suite/test_suite.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::hbs {

namespace {

// Write a project that uses the library `geom`, which has a tagfile
//
// Names that end with `impl` are implementation-defined.
TestProject
writeURLTestProject(
    std::string_view const source,
    std::string_view const tagfile,
    report::Reporter& reporter)
{
    reporter.setMinimumLevel(report::Level::fatal);
    TestProject project = makeTestProject("mrdocs-hbs-urls", {}, reporter);
    std::string const root(project.src.path());
    std::string const tagfilePath = files::appendPath(root, "geom.tag");
    BOOST_TEST(files::writeFileText(
        files::appendPath(root, "input.cpp"), source).has_value());
    BOOST_TEST(files::writeFileText(tagfilePath, tagfile).has_value());
    Config& config = project.config;
    config.useCppreferenceTagfile = false;
    config.logLevel = ConfigSchema::LogLevel::Fatal;
    config.showEnumConstants = false;
    config.excludeSymbols = {SymbolGlobPattern::create("geom::**").value()};
    config.implementationDefined = {
        SymbolGlobPattern::create("impl").value(),
        SymbolGlobPattern::create("**::impl").value()};
    config.inputTagfiles = {PathMapEntry{
        files::makePosixStyle(tagfilePath), "https://geom.example"}};
    return project;
}

// The corpus of a project that uses the library `geom`, and its URLs
struct URLTestProject
{
    report::Reporter reporter;
    TestProject project;
    Corpus corpus;
    HandlebarsURLGenerator urls;

    URLTestProject(
        std::string_view const source, std::string_view const tagfile)
        : project(writeURLTestProject(source, tagfile, reporter))
        , corpus(Corpus::build(project.config, reporter).value())
        , urls(corpus, project.config, "html")
    {
    }

    // `urls` refers to the other members
    URLTestProject(URLTestProject const&) = delete;
};

} // (anon)

struct HandlebarsURLGeneratorTest
{
    void
    testGeneratedPage()
    {
        URLTestProject const project(
            "namespace lib { struct box { void get(); }; }\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>lib::box</name><filename>box.html</filename>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& box = corpus.lookup("lib::box").value();
        Symbol const& get = corpus.lookup("lib::box::get").value();
        BOOST_TEST(urls.getURL(box).value() == "/lib/box.html");
        BOOST_TEST(urls.getURL(get).value() == "/lib/box/get.html");
    }

    // A dependency has no page, so its URL comes from the tagfile
    void
    testPageOfTagfile()
    {
        URLTestProject const project(
            "namespace geom { struct point {}; }\n"
            "void f(geom::point);\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::point</name><filename>point.html</filename>\n"
            "</compound>\n"
            "<compound kind=\"namespace\">\n"
            "<name>geom</name><filename>geom.html</filename>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& point = corpus.lookup("geom::point").value();
        Symbol const& geom = corpus.lookup("geom").value();
        BOOST_TEST(urls.getURL(point).value() ==
            "https://geom.example/point.html");
        BOOST_TEST(urls.getURL(geom).value() ==
            "https://geom.example/geom.html");
    }

    // The parameters and the qualifiers tell which member of the tagfile an
    // overload is
    void
    testOverloadsOfTagfile()
    {
        URLTestProject const project(
            "namespace geom {\n"
            "void g(int);\n"
            "void g(char);\n"
            "struct point {\n"
            "    void m(int) const;\n"
            "    void m(int) &;\n"
            "    void m(int) &&;\n"
            "    void m(int) volatile;\n"
            "    void v(int);\n"
            "    void v(int, ...);\n"
            "};\n"
            "}\n"
            "struct user : geom::point { using geom::point::m; using geom::point::v; };\n"
            "using geom::g;\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::point</name><filename>point.html</filename>\n"
            "<member kind=\"function\"><name>m</name>\n"
            "<anchorfile>point.html</anchorfile><anchor>m1</anchor>\n"
            "<arglist>(int) const</arglist></member>\n"
            "<member kind=\"function\"><name>m</name>\n"
            "<anchorfile>point.html</anchorfile><anchor>m2</anchor>\n"
            "<arglist>(int) &amp;</arglist></member>\n"
            "<member kind=\"function\"><name>m</name>\n"
            "<anchorfile>point.html</anchorfile><anchor>m3</anchor>\n"
            "<arglist>(int) &amp;&amp;</arglist></member>\n"
            "<member kind=\"function\"><name>m</name>\n"
            "<anchorfile>point.html</anchorfile><anchor>m4</anchor>\n"
            "<arglist>(int) volatile</arglist></member>\n"
            "<member kind=\"function\"><name>v</name>\n"
            "<anchorfile>point.html</anchorfile><anchor>v1</anchor>\n"
            "<arglist>(int)</arglist></member>\n"
            "<member kind=\"function\"><name>v</name>\n"
            "<anchorfile>point.html</anchorfile><anchor>v2</anchor>\n"
            "<arglist>(int, ...)</arglist></member>\n"
            "</compound>\n"
            "<compound kind=\"namespace\">\n"
            "<name>geom</name><filename>geom.html</filename>\n"
            "<member kind=\"function\"><name>g</name>\n"
            "<anchorfile>geom.html</anchorfile><anchor>g1</anchor>\n"
            "<arglist>(int)</arglist></member>\n"
            "<member kind=\"function\"><name>g</name>\n"
            "<anchorfile>geom.html</anchorfile><anchor>g2</anchor>\n"
            "<arglist>(char)</arglist></member>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& gInt = corpus.lookup("geom::g(int)").value();
        Symbol const& gChar = corpus.lookup("geom::g(char)").value();
        Symbol const& mConst =
            corpus.lookup("geom::point::m(int) const").value();
        Symbol const& mLValue = corpus.lookup("geom::point::m(int) &").value();
        Symbol const& mRValue = corpus.lookup("geom::point::m(int) &&").value();
        Symbol const& mVolatile =
            corpus.lookup("geom::point::m(int) volatile").value();
        Symbol const& v = corpus.lookup("geom::point::v(int)").value();
        Symbol const& vVariadic =
            corpus.lookup("geom::point::v(int, ...)").value();
        BOOST_TEST(urls.getURL(gInt).value() ==
            "https://geom.example/geom.html#g1");
        BOOST_TEST(urls.getURL(gChar).value() ==
            "https://geom.example/geom.html#g2");
        BOOST_TEST(urls.getURL(mConst).value() ==
            "https://geom.example/point.html#m1");
        BOOST_TEST(urls.getURL(mLValue).value() ==
            "https://geom.example/point.html#m2");
        BOOST_TEST(urls.getURL(mRValue).value() ==
            "https://geom.example/point.html#m3");
        BOOST_TEST(urls.getURL(mVolatile).value() ==
            "https://geom.example/point.html#m4");
        BOOST_TEST(urls.getURL(v).value() ==
            "https://geom.example/point.html#v1");
        BOOST_TEST(urls.getURL(vVariadic).value() ==
            "https://geom.example/point.html#v2");
    }

    // A using-declaration of the project has a page, and the function that it
    // names does not
    void
    testUsingDeclaration()
    {
        URLTestProject const project(
            "namespace geom { void g(int); }\n"
            "using geom::g;\n",
            "<tagfile>\n"
            "<compound kind=\"namespace\">\n"
            "<name>geom</name><filename>geom.html</filename>\n"
            "<member kind=\"function\"><name>g</name>\n"
            "<anchorfile>geom.html</anchorfile><anchor>g1</anchor>\n"
            "<arglist>(int)</arglist></member>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        for (Symbol const& symbol : corpus)
        {
            if (symbol.isUsing())
            {
                BOOST_TEST(urls.getURL(symbol).value() == "/g.html");
            }
        }
        Symbol const& g = corpus.lookup("geom::g(int)").value();
        BOOST_TEST(urls.getURL(g).value() ==
            "https://geom.example/geom.html#g1");
    }

    // The page of `geom::box<int>` does not document the template, so neither
    // `geom::box` nor `geom::box<double>` has a URL
    void
    testTagfileWithoutPrimaryTemplate()
    {
        URLTestProject const project(
            "namespace geom { template <class T> struct box {}; }\n"
            "void f(geom::box<double>);\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::box&lt; int &gt;</name><filename>box_int.html</filename>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& box = corpus.lookup("geom::box").value();
        BOOST_TEST(!urls.getURL(box));
        BOOST_TEST(urls.getReferenceURL("geom::box<int>").value() ==
            "https://geom.example/box_int.html");
        BOOST_TEST(!urls.getReferenceURL("geom::box<double>"));
        BOOST_TEST(!urls.getReferenceURL("geom::box<long>"));
        BOOST_TEST(!urls.getReferenceURL("geom::box"));
    }

    // A name can be in the project, in a tagfile, or in none
    void
    testReference()
    {
        URLTestProject const project(
            "namespace lib { struct box {}; }\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::point</name><filename>point.html</filename>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        SymbolID const& lib = corpus.lookup("lib").value().id;
        BOOST_TEST(urls.getReferenceURL("lib::box").value() == "/lib/box.html");
        BOOST_TEST(urls.getReferenceURL("box", lib).value() == "/lib/box.html");
        BOOST_TEST(!urls.getReferenceURL("box"));
        BOOST_TEST(urls.getReferenceURL("geom::point").value() ==
            "https://geom.example/point.html");
        BOOST_TEST(!urls.getReferenceURL("geom::nothing"));
        BOOST_TEST(!urls.getReferenceURL(""));
    }

    // A symbol that the tagfile leaves out links to the class or enum around it
    //
    // A namespace does not count, so `geom::missing` has no link although the
    // tagfile has a page for `geom`.
    void
    testDependencyInsideClassOfTagfile()
    {
        URLTestProject const project(
            "namespace geom {\n"
            "struct shape { struct iterator { struct tag {}; }; };\n"
            "enum class color { red };\n"
            "struct missing { struct inner {}; };\n"
            "}\n"
            "void f(geom::shape::iterator, geom::shape::iterator::tag,\n"
            "    geom::missing, geom::missing::inner, geom::color);\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::shape</name><filename>shape.html</filename>\n"
            "</compound>\n"
            "<compound kind=\"namespace\">\n"
            "<name>geom</name><filename>geom.html</filename>\n"
            "<member kind=\"enumeration\"><name>color</name>\n"
            "<anchorfile>geom.html</anchorfile><anchor>c1</anchor>\n"
            "<arglist></arglist></member>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& shape = corpus.lookup("geom::shape").value();
        Symbol const& iterator = corpus.lookup("geom::shape::iterator").value();
        Symbol const& tag = corpus.lookup("geom::shape::iterator::tag").value();
        Symbol const& missing = corpus.lookup("geom::missing").value();
        Symbol const& inner = corpus.lookup("geom::missing::inner").value();
        Symbol const& color = corpus.lookup("geom::color").value();
        BOOST_TEST(urls.getURL(shape).value() ==
            "https://geom.example/shape.html");
        BOOST_TEST(urls.getURL(iterator).value() ==
            "https://geom.example/shape.html");
        BOOST_TEST(urls.getURL(tag).value() ==
            "https://geom.example/shape.html");
        BOOST_TEST(!urls.getURL(missing));
        BOOST_TEST(!urls.getURL(inner));
        BOOST_TEST(urls.getURL(color).value() ==
            "https://geom.example/geom.html#c1");
    }

    // The project hides these symbols, so they have no link to a tagfile either
    void
    testImplementationDefined()
    {
        URLTestProject const project(
            "namespace lib { struct box { struct impl {}; impl get(); }; }\n"
            "/// A namespace.\n"
            "namespace impl {}\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>lib::box::impl</name><filename>impl.html</filename>\n"
            "</compound>\n"
            "<compound kind=\"namespace\">\n"
            "<name>impl</name><filename>hidden.html</filename>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& hidden = corpus.lookup("impl").value();
        Symbol const& hiddenMember = corpus.lookup("lib::box::impl").value();
        BOOST_TEST(!urls.getURL(hidden));
        BOOST_TEST(!urls.getURL(hiddenMember));
    }

    // With `show-enum-constants: false`, an enumerator links to its enum
    void
    testHiddenEnumerator()
    {
        URLTestProject const project(
            "namespace lib { enum class level { low }; }\n",
            "<tagfile></tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& low = corpus.lookup("lib::level::low").value();
        BOOST_TEST(urls.getURL(low).value() == "/lib/level.html");
    }

    // The enumerator of `box<int>::color` links to the enum of the template
    void
    testHiddenEnumeratorOfInstantiation()
    {
        URLTestProject const project(
            "template <class T> struct box { enum color { red }; };\n"
            "struct user : box<int> {};\n"
            "void f(box<int>::color);\n",
            "<tagfile></tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        Symbol const& color = corpus.lookup("box::color").value();
        std::string const page = urls.getURL(color).value();
        BOOST_TEST(page.ends_with("/color.html"));
        int enumerators = 0;
        for (Symbol const& symbol : corpus)
        {
            if (symbol.isEnumConstant())
            {
                ++enumerators;
                BOOST_TEST(urls.getURL(symbol).value() == page);
            }
        }
        BOOST_TEST_EQ(enumerators, 2);
    }

    // A type links to the specialization that its arguments select
    void
    testSpecializationInSignature()
    {
        URLTestProject const project(
            "template <class T> struct box {};\n"
            "template <class T> struct box<T*> {};\n"
            "template <class T> struct box<T const*> {};\n"
            "template <> struct box<char> {};\n"
            "template <class T>\n"
            "void f(box<int>, box<int*>, box<int const*>, box<char>, box<T>);\n",
            "<tagfile></tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        Symbol const& primary =
            corpus.get(params[0].Type->namedSymbol()).value();
        Symbol const& pointer =
            corpus.get(params[1].Type->namedSymbol()).value();
        Symbol const& constPointer =
            corpus.get(params[2].Type->namedSymbol()).value();
        Symbol const& explicitOne =
            corpus.get(params[3].Type->namedSymbol()).value();
        Symbol const& dependent =
            corpus.get(params[4].Type->namedSymbol()).value();
        BOOST_TEST(urls.getURL(primary).value().starts_with("/box"));
        BOOST_TEST(urls.getURL(primary).value() != urls.getURL(pointer).value());
        BOOST_TEST(urls.getURL(primary).value() != urls.getURL(constPointer).value());
        BOOST_TEST(urls.getURL(primary).value() != urls.getURL(explicitOne).value());
        BOOST_TEST(urls.getURL(pointer).value() != urls.getURL(constPointer).value());
        BOOST_TEST(urls.getURL(pointer).value() != urls.getURL(explicitOne).value());
        BOOST_TEST(urls.getURL(constPointer).value() != urls.getURL(explicitOne).value());
        // The arguments of a dependent name select no specialization
        BOOST_TEST(urls.getURL(dependent).value() == urls.getURL(primary).value());
    }

    // A pack given to a parameter without one matches only when nothing else does
    //
    // `V` has a parameter pack and the parameter `C` has none, so C++ picks the
    // primary template for `box<V<int>>`.
    void
    testPackMatchInSignature()
    {
        URLTestProject const project(
            "template <class...> struct V {};\n"
            "template <class T> struct box { static constexpr int n = 0; };\n"
            "template <template <class> class C, class T>\n"
            "struct box<C<T>> { static constexpr int n = 1; };\n"
            "void f(box<V<int>>, box<int>);\n",
            "<tagfile></tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        Symbol const& ofPack =
            corpus.get(params[0].Type->namedSymbol()).value();
        Symbol const& primary =
            corpus.get(params[1].Type->namedSymbol()).value();
        BOOST_TEST(urls.getURL(ofPack).value() == urls.getURL(primary).value());
    }

    // The variable makes Clang instantiate `made<V<int>>`, so the answer is the
    // one of Clang
    void
    testPackMatchOfInstantiation()
    {
        URLTestProject const project(
            "template <class...> struct V {};\n"
            "template <class T> struct made {};\n"
            "template <template <class> class C, class T>\n"
            "struct made<C<T>> {};\n"
            "made<V<int>> variable;\n"
            "void f(made<V<int>>, made<int>);\n",
            "<tagfile></tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        Symbol const& ofPack =
            corpus.get(params[0].Type->namedSymbol()).value();
        Symbol const& primary =
            corpus.get(params[1].Type->namedSymbol()).value();
        BOOST_TEST(urls.getURL(ofPack).value() == urls.getURL(primary).value());
    }

    // Only `two<C<T...>>` matches two arguments
    void
    testPackSpecializationInSignature()
    {
        URLTestProject const project(
            "template <class...> struct V {};\n"
            "template <class T> struct two {};\n"
            "template <template <class...> class C, class... T>\n"
            "struct two<C<T...>> {};\n"
            "template <template <class> class C, class T>\n"
            "struct two<C<T>> {};\n"
            "void f(two<V<int>>, two<V<int, int>>, two<int>);\n",
            "<tagfile></tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        Symbol const& ofOne =
            corpus.get(params[0].Type->namedSymbol()).value();
        Symbol const& ofTwo =
            corpus.get(params[1].Type->namedSymbol()).value();
        Symbol const& primary =
            corpus.get(params[2].Type->namedSymbol()).value();
        BOOST_TEST(urls.getURL(ofOne).value() == urls.getURL(ofTwo).value());
        BOOST_TEST(urls.getURL(ofOne).value() != urls.getURL(primary).value());
    }

    // A member template of an instantiation has the specializations of the
    // template
    void
    testMemberSpecializationInSignature()
    {
        URLTestProject const project(
            "template <class A> struct out {\n"
            "    template <class T> struct box {};\n"
            "    template <class T> struct box<T*> {};\n"
            "};\n"
            "void f(out<int>::box<char>, out<int>::box<char*>,\n"
            "    out<long>::box<int*>);\n",
            "<tagfile></tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        Symbol const& primary =
            corpus.get(params[0].Type->namedSymbol()).value();
        Symbol const& pointer =
            corpus.get(params[1].Type->namedSymbol()).value();
        Symbol const& otherPointer =
            corpus.get(params[2].Type->namedSymbol()).value();
        BOOST_TEST(urls.getURL(pointer).value() == urls.getURL(otherPointer).value());
        BOOST_TEST(urls.getURL(pointer).value() != urls.getURL(primary).value());
    }

    // A specialization that the tagfile leaves out has the page of the primary
    // template
    void
    testLibrarySpecializationInSignature()
    {
        URLTestProject const project(
            "namespace geom {\n"
            "template <class T> struct list {};\n"
            "template <class T> struct list<T*> {};\n"
            "template <class T> struct list<T&> {};\n"
            "template <> struct list<char> {};\n"
            "template <> struct list<bool> {};\n"
            "}\n"
            "void f(geom::list<int>, geom::list<int*>, geom::list<char>,\n"
            "    geom::list<int&>, geom::list<bool>);\n",
            "<tagfile>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::list</name><filename>list.html</filename>\n"
            "<templarg>class T</templarg>\n"
            "</compound>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::list&lt; T * &gt;</name><filename>list_ptr.html</filename>\n"
            "<templarg>class T</templarg>\n"
            "</compound>\n"
            "<compound kind=\"struct\">\n"
            "<name>geom::list&lt; char &gt;</name><filename>list_char.html</filename>\n"
            "</compound>\n"
            "</tagfile>\n");
        Corpus const& corpus = project.corpus;
        HandlebarsURLGenerator const& urls = project.urls;
        std::vector<Param> const& params =
            corpus.lookup("f").value().asFunction().Params;
        Symbol const& primary =
            corpus.get(params[0].Type->namedSymbol()).value();
        Symbol const& pointer =
            corpus.get(params[1].Type->namedSymbol()).value();
        Symbol const& ofChar =
            corpus.get(params[2].Type->namedSymbol()).value();
        Symbol const& reference =
            corpus.get(params[3].Type->namedSymbol()).value();
        Symbol const& ofBool =
            corpus.get(params[4].Type->namedSymbol()).value();
        BOOST_TEST(urls.getURL(primary).value() ==
            "https://geom.example/list.html");
        BOOST_TEST(urls.getURL(pointer).value() ==
            "https://geom.example/list_ptr.html");
        BOOST_TEST(urls.getURL(ofChar).value() ==
            "https://geom.example/list_char.html");
        BOOST_TEST(urls.getURL(reference).value() ==
            "https://geom.example/list.html");
        BOOST_TEST(urls.getURL(ofBool).value() ==
            "https://geom.example/list.html");
    }

    void
    run()
    {
        testGeneratedPage();
        testPageOfTagfile();
        testOverloadsOfTagfile();
        testUsingDeclaration();
        testTagfileWithoutPrimaryTemplate();
        testReference();
        testDependencyInsideClassOfTagfile();
        testImplementationDefined();
        testHiddenEnumerator();
        testHiddenEnumeratorOfInstantiation();
        testSpecializationInSignature();
        testPackMatchInSignature();
        testPackMatchOfInstantiation();
        testPackSpecializationInSignature();
        testMemberSpecializationInSignature();
        testLibrarySpecializationInSignature();
    }
};

TEST_SUITE(
    HandlebarsURLGeneratorTest,
    "clang.mrdocs.Generators.hbs.HandlebarsURLGenerator");

} // mrdocs::hbs
