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
#include <cstddef>
#include <string>
#include <string_view>

namespace mrdocs {

// The warnings of the function object finalizer, counted on the reporter of
// the build of a project with one source.
struct FunctionObjectFinalizerTest
{
    // The number of warnings the build of `source` reports, with the symbols
    // that match `excluded` left out
    static std::size_t
    warningCount(
        std::string_view const source,
        std::string_view const excluded = {})
    {
        report::Reporter reporter;
        TestProject project = makeTestProject(
            "mrdocs-function-object-finalizer", {}, reporter);
        BOOST_TEST(files::writeFileText(
            files::appendPath(project.src.path(), "input.cpp"), source)
                .has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        config.warnIfUndocumented = false;
        config.warnNoParamdoc = false;
        if (!excluded.empty())
        {
            config.excludeSymbols.push_back(
                SymbolGlobPattern::create(excluded).value());
        }
        // Loading the configuration of the project warns too
        std::size_t const before = reporter.results().warnCount;
        BOOST_TEST(Corpus::build(config, reporter).has_value());
        return reporter.results().warnCount - before;
    }

    // A command that cannot make a function object is reported, also when the
    // comment holds nothing else: the declared type does not name a class
    // directly, is a class with no call operator, or is not extracted, or
    // the variable is a non-static data member
    void
    testCommandWithoutEffectWarns()
    {
        BOOST_TEST(warningCount(
            "/** @functionobject */\n"
            "inline constexpr int n = 0;\n") == 1);
        std::string_view const mine =
            "/// A type.\n"
            "struct mine { /// Compare.\n bool operator()(int) const; };\n"
            "/// An alias.\nusing al = mine;\n";
        BOOST_TEST(warningCount(std::string(mine) +
            "/** @functionobject */\ninline constexpr al v{};\n") == 1);
        BOOST_TEST(warningCount(std::string(mine) +
            "/// A value.\ninline constexpr mine m{};\n"
            "/** @functionobject */\n"
            "inline constexpr mine const& r = m;\n") == 1);
        BOOST_TEST(warningCount(std::string(mine) +
            "/// A holder.\nstruct holder {\n"
            "    /** @functionobject */\n    mine a;\n"
            "    /// Unmarked.\n    mine b;\n};\n") == 1);
        BOOST_TEST(warningCount(
            "/// A type.\nstruct empty {};\n"
            "/** @functionobject */\n"
            "inline constexpr empty e{};\n") == 1);
        BOOST_TEST(warningCount(
            "namespace ext {\n"
            "struct less { bool operator()(int, int) const; };\n"
            "}\n"
            "/** @functionobject */\n"
            "inline constexpr ext::less l{};\n", "ext::**") == 1);
        BOOST_TEST(warningCount(
            "/// A type.\n"
            "struct less { /// Compare.\n bool operator()(int) const; };\n"
            "/** @functionobject */\n"
            "inline constexpr less l{};\n") == 0);
    }

    void
    run()
    {
        testCommandWithoutEffectWarns();
    }
};

TEST_SUITE(FunctionObjectFinalizerTest,
    "clang.mrdocs.Metadata.Finalizers.FunctionObjectFinalizer");

} // mrdocs
