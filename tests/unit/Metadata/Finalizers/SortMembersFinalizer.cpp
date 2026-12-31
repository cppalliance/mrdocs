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
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <test_suite/test_suite.hpp>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

namespace mrdocs {

// The order of the constants of an enum `E`, in the corpus of a project.
struct SortMembersFinalizerTest
{
    using File = std::pair<std::string_view, std::string_view>;

    // The names of the constants of `E`, separated by spaces, in the order
    // the corpus of the project with `files` lists them
    static std::string
    constants(std::initializer_list<File> files, bool sortMembers = true)
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project = makeTestProject(
            "mrdocs-sort-members-finalizer", {}, reporter);
        for (auto const& [name, text] : files)
        {
            BOOST_TEST(files::writeFileText(
                files::appendPath(project.src.path(), name), text)
                    .has_value());
        }
        Config& config = project.config;
        config.sortMembers = sortMembers;
        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus, {});
        Expected<Symbol const&> E = std::as_const(*corpus).lookup("E");
        BOOST_TEST(E.has_value());
        MRDOCS_CHECK_OR(E, {});
        std::string names;
        for (SymbolID const& id : E->asEnum().Constants)
        {
            names += names.empty() ? "" : " ";
            names += corpus->get(id).Name;
        }
        return names;
    }

    // Each translation unit sees one of the two conditional constants, so
    // the merged list has one of them after `d`, whichever unit is first.
    void
    testConstantsOfSeveralUnits()
    {
        for (bool const sortMembers : {true, false})
        {
            BOOST_TEST_EQ(constants({
                {"e.hpp",
                    "enum class E {\n"
                    "    a,\n"
                    "#ifdef FIRST\n"
                    "    b,\n"
                    "#else\n"
                    "    c,\n"
                    "#endif\n"
                    "    d\n"
                    "};\n"},
                {"first.cpp", "#define FIRST\n#include \"e.hpp\"\n"},
                {"second.cpp", "#include \"e.hpp\"\n"}}, sortMembers),
                "a b c d");
        }
    }

    // The positions say nothing about the order of these constants
    void
    testConstantsWithoutAnOrder()
    {
        BOOST_TEST_EQ(constants({
            {"names.inc", "a\n"},
            {"input.cpp", "enum class E { b,\n#include \"names.inc\"\n};\n"}}),
            "b a");
        BOOST_TEST_EQ(constants({
            {"input.cpp",
                "#define TWO b, a\n"
                "enum class E { c, TWO };\n"}}),
            "c b a");
    }

    void
    run()
    {
        testConstantsOfSeveralUnits();
        testConstantsWithoutAnOrder();
    }
};

TEST_SUITE(SortMembersFinalizerTest,
    "clang.mrdocs.Metadata.Finalizers.SortMembersFinalizer");

} // mrdocs
