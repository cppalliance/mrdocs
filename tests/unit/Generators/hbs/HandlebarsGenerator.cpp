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
#include <mrdocs/Extensions/GeneratorRegistry.hpp>
#include <mrdocs/Generator.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Filesystem/Temp.hpp>
#include <test_suite/test_suite.hpp>
#include <initializer_list>
#include <string>
#include <string_view>

namespace mrdocs::hbs {

struct HandlebarsGeneratorTest
{
    // The scratch output folder of one run, with the built-in generators
    // named by `generators` built into it.
    struct Run
    {
        ScopedTempDirectory out{"mrdocs-hbs-tagfile-out"};
        ScopedTempDirectory elsewhere{"mrdocs-hbs-tagfile-elsewhere"};

        // Whether the file `path`, relative to the output folder, exists
        bool
        wrote(std::string_view path) const
        {
            return files::exists(files::appendPath(out.path(), path));
        }
    };

    // Build each generator of `generators`, a YAML list, with `yaml` added
    // to the configuration. `$OUT` and `$ELSEWHERE` in `yaml` are the two
    // folders of the run.
    static Expected<void>
    build(
        Run const& run,
        std::initializer_list<std::string_view> const generators,
        std::string yaml,
        char const* argument = nullptr)
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-hbs-tagfile", {}, reporter);
        auto const substitute = [&](std::string_view name, std::string_view value)
        {
            for (std::size_t at = yaml.find(name);
                at != std::string::npos;
                at = yaml.find(name))
            {
                yaml.replace(at, name.size(), value);
            }
        };
        substitute("$OUT", run.out.path());
        substitute("$ELSEWHERE", run.elsewhere.path());

        std::string const srcDir(project.src.path());
        std::string const addons = files::appendPath(
            MRDOCS_TEST_FILES_DIR, "../../../data/mrdocs/addons");
        std::string list;
        for (std::string_view const id: generators)
        {
            list += list.empty() ? "" : ", ";
            list += id;
        }
        std::string const configYaml =
            "source-root: " + srcDir + "\n"
            "addons: " + files::normalizePath(addons) + "\n"
            "input:\n  - " + srcDir + "\n"
            "use-cppreference-tagfile: false\n"
            "generator: [" + list + "]\n" + yaml;
        ReferenceDirectories dirs;
        dirs.cwd = srcDir;
        dirs.mrdocsRoot = srcDir;
        Config config;
        char const* argv[] = {"mrdocs", argument, nullptr};
        BOOST_TEST(Config::loadString(config, configYaml,
            files::appendPath(srcDir, "mrdocs.yml"), dirs, argv, reporter)
            .has_value());

        Expected<Corpus> corpus = Corpus::build(config, reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus, {});
        GeneratorRegistry registry;
        for (std::string_view const id: generators)
        {
            Generator const* const generator = registry.find(id);
            BOOST_TEST(generator != nullptr);
            MRDOCS_CHECK_OR(generator, {});
            MRDOCS_TRY(generator->build(*corpus, config, reporter));
        }
        return {};
    }

    // Whether the text of the file at `path` holds `text`
    static bool
    holds(std::string const& path, std::string_view const text)
    {
        return files::getFileText(path).value_or("").find(text) !=
            std::string::npos;
    }

    void
    testDefaultIsNextToTheOutput()
    {
        Run const one;
        BOOST_TEST(build(one, {"html"}, "output: $OUT\n").has_value());
        BOOST_TEST(one.wrote("reference.tag.xml"));

        Run const two;
        BOOST_TEST(build(two, {"html", "adoc"}, "output: $OUT\n").has_value());
        BOOST_TEST(two.wrote("html/reference.tag.xml"));
        BOOST_TEST(two.wrote("adoc/reference.tag.xml"));
    }

    void
    testRelativeValueKeepsItsFolder()
    {
        for (std::string_view const multipage: {"true", "false"})
        {
            std::string const yaml =
                "output: $OUT\noutput-tagfile: tags/lib.tag.xml\n"
                "multipage: " + std::string(multipage) + "\n";
            Run const one;
            BOOST_TEST(build(one, {"html"}, yaml).has_value());
            BOOST_TEST(one.wrote("tags/lib.tag.xml"));
            BOOST_TEST(!one.wrote("lib.tag.xml"));

            Run const two;
            BOOST_TEST(build(two, {"html", "adoc"}, yaml).has_value());
            BOOST_TEST(two.wrote("html/tags/lib.tag.xml"));
            BOOST_TEST(two.wrote("adoc/tags/lib.tag.xml"));
        }

        // A single page named by the output
        Run const file;
        BOOST_TEST(build(file, {"html"},
            "output: $OUT/page.html\nmultipage: false\n"
            "output-tagfile: tags/lib.tag.xml\n").has_value());
        BOOST_TEST(file.wrote("page.html"));
        BOOST_TEST(file.wrote("tags/lib.tag.xml"));
    }

    void
    testAbsoluteValue()
    {
        for (std::string_view const folder: {"$ELSEWHERE", "$OUT/kept"})
        {
            std::string const yaml = "output: $OUT\noutput-tagfile: " +
                std::string(folder) + "/x.tag.xml\n";
            bool const inside = folder != "$ELSEWHERE";

            Run const one;
            BOOST_TEST(build(one, {"html"}, yaml).has_value());
            bool const wroteInside = one.wrote("kept/x.tag.xml");
            bool const wroteElsewhere = files::exists(files::appendPath(
                one.elsewhere.path(), "x.tag.xml"));
            BOOST_TEST((wroteInside == inside));
            BOOST_TEST((wroteElsewhere != inside));

            Run const two;
            BOOST_TEST(build(two, {"html", "adoc"}, yaml).has_value());
            BOOST_TEST(two.wrote("html/x.tag.xml"));
            BOOST_TEST(two.wrote("adoc/x.tag.xml"));
            BOOST_TEST(!two.wrote("kept/x.tag.xml"));
        }
    }

    void
    testValueThatClimbsOut()
    {
        std::string const yaml =
            "output: $OUT/site\noutput-tagfile: ../x.tag.xml\n";
        Run const one;
        BOOST_TEST(build(one, {"html"}, yaml).has_value());
        BOOST_TEST(one.wrote("x.tag.xml"));
        BOOST_TEST(!one.wrote("site/x.tag.xml"));

        Run const two;
        BOOST_TEST(build(two, {"html", "adoc"}, yaml).has_value());
        BOOST_TEST(two.wrote("site/html/x.tag.xml"));
        BOOST_TEST(two.wrote("site/adoc/x.tag.xml"));
        BOOST_TEST(!two.wrote("site/x.tag.xml"));
    }

    void
    testDiskDoesNotChangeThePlace()
    {
        // A folder with a `.` in its name, which is missing on the first run
        // and there on the second
        Run const dotted;
        for (int run = 0; run < 2; ++run)
        {
            BOOST_TEST(
                build(dotted, {"html"}, "output: $OUT/docs-1.0\n").has_value());
            BOOST_TEST(dotted.wrote("docs-1.0/reference.tag.xml"));
            BOOST_TEST(!dotted.wrote("reference.tag.xml"));
        }

        // A single page named by the output, with two generators
        Run const page;
        BOOST_TEST(build(page, {"html", "adoc"},
            "output: $OUT/page.html\nmultipage: false\n"
            "output-tagfile: tags/lib.tag.xml\n").has_value());
        BOOST_TEST(page.wrote("page.html/html/tags/lib.tag.xml"));
        BOOST_TEST(page.wrote("page.html/adoc/tags/lib.tag.xml"));
    }

    void
    testEmptyGlobalValueWritesNone()
    {
        for (std::string_view const key: {"output-tagfile", "tagfile"})
        {
            Run const run;
            BOOST_TEST(build(run, {"html"},
                "output: $OUT\n" + std::string(key) + ": \"\"\n")
                    .has_value());
            BOOST_TEST(!run.wrote("reference.tag.xml"));
        }

        Run const argument;
        BOOST_TEST(build(argument, {"html"}, "output: $OUT\n",
            "--output-tagfile=").has_value());
        BOOST_TEST(!argument.wrote("reference.tag.xml"));
    }

    void
    testValueThatIsNotAString()
    {
        for (std::string_view const value: {"false", "2.0-lib.tag.xml"})
        {
            Run const run;
            Expected<void> const built = build(run, {"html"},
                "output: $OUT\n"
                "generator-options:\n"
                "  html:\n"
                "    output-tagfile: " + std::string(value) + "\n");
            BOOST_TEST(!built.has_value());
            if (!built)
            {
                BOOST_TEST(built.error().message().find(
                    "`generator-options.html.output-tagfile` option: "
                    "expected a string") != std::string::npos);
            }
        }

        Run const empty;
        BOOST_TEST(build(empty, {"html"},
            "output: $OUT\n"
            "generator-options:\n"
            "  html:\n"
            "    output-tagfile:\n").has_value());
        BOOST_TEST(!empty.wrote("reference.tag.xml"));
    }

    void
    testMultipageThatIsNotABoolean()
    {
        for (std::string_view const value: {"\"false\"", "0"})
        {
            Run const run;
            Expected<void> const built = build(run, {"html"},
                "output: $OUT\n"
                "generator-options:\n"
                "  html:\n"
                "    multipage: " + std::string(value) + "\n");
            BOOST_TEST(!built.has_value());
            if (!built)
            {
                BOOST_TEST(built.error().message().find(
                    "`generator-options.html.multipage` option: "
                    "expected a Boolean") != std::string::npos);
            }
        }

        // An empty value leaves the global one
        Run const empty;
        BOOST_TEST(build(empty, {"html"},
            "output: $OUT\nmultipage: true\n"
            "generator-options:\n"
            "  html:\n"
            "    multipage:\n").has_value());
        BOOST_TEST(empty.wrote("Widget.html"));
    }

    void
    testFolderInTheWay()
    {
        Run const run;
        BOOST_TEST(files::createDirectory(
            files::appendPath(run.out.path(), "taken")).has_value());
        BOOST_TEST(!build(run, {"html"},
            "output: $OUT\noutput-tagfile: taken\n").has_value());
    }

    void
    testTagfileNamesThePageOfTheGenerator()
    {
        Run const block;
        BOOST_TEST(build(block, {"html"},
            "output: $OUT\nmultipage: false\n"
            "generator-options:\n"
            "  html:\n"
            "    output: $OUT/site/p.html\n").has_value());
        BOOST_TEST(holds(files::appendPath(
            block.out.path(), "site/reference.tag.xml"), "p.html#"));

        Run const folder;
        BOOST_TEST(build(folder, {"html"},
            "output: $OUT/q.html\nmultipage: false\n"
            "generator-options:\n"
            "  html:\n"
            "    output: $OUT/site\n").has_value());
        BOOST_TEST(holds(files::appendPath(
            folder.out.path(), "site/reference.tag.xml"), "reference.html#"));
    }

    void
    testLinksFollowTheMultipageOfTheGenerator()
    {
        // One page, so every link and tagfile entry points into it
        Run const page;
        BOOST_TEST(build(page, {"html", "adoc"},
            "output: $OUT\nmultipage: true\n"
            "generator-options:\n"
            "  html:\n"
            "    multipage: false\n").has_value());
        std::string const html =
            files::appendPath(page.out.path(), "html/reference.html");
        BOOST_TEST(holds(html, "href=\"#Widget\""));
        BOOST_TEST(!holds(html, "Widget.html"));
        std::string const pageTags =
            files::appendPath(page.out.path(), "html/reference.tag.xml");
        BOOST_TEST(holds(pageTags, "reference.html#Widget"));
        BOOST_TEST(!holds(pageTags, "Widget.html"));

        // The other generator keeps the global value
        BOOST_TEST(page.wrote("adoc/Widget.adoc"));
        BOOST_TEST(holds(files::appendPath(
            page.out.path(), "adoc/reference.tag.xml"), "Widget.adoc"));

        // A page for each symbol, so the links name the pages
        Run const pages;
        BOOST_TEST(build(pages, {"html"},
            "output: $OUT\nmultipage: false\n"
            "generator-options:\n"
            "  html:\n"
            "    multipage: true\n").has_value());
        BOOST_TEST(pages.wrote("Widget.html"));
        std::string const index =
            files::appendPath(pages.out.path(), "index.html");
        BOOST_TEST(holds(index, "Widget.html\""));
        BOOST_TEST(!holds(index, "href=\"#Widget\""));
        BOOST_TEST(holds(files::appendPath(
            pages.out.path(), "reference.tag.xml"), "Widget.html"));
    }

    void
    testGeneratorOptionsWin()
    {
        Run const run;
        BOOST_TEST(build(run, {"html", "adoc"},
            "output: $OUT\noutput-tagfile: global.tag.xml\n"
            "generator-options:\n"
            "  html:\n"
            "    output-tagfile: own/html.tag.xml\n").has_value());
        BOOST_TEST(run.wrote("html/own/html.tag.xml"));
        BOOST_TEST(!run.wrote("html/global.tag.xml"));
        BOOST_TEST(run.wrote("adoc/global.tag.xml"));

        Run const absolute;
        BOOST_TEST(build(absolute, {"html"},
            "output: $OUT\n"
            "generator-options:\n"
            "  html:\n"
            "    output-tagfile: $ELSEWHERE/own.tag.xml\n").has_value());
        BOOST_TEST(files::exists(
            files::appendPath(absolute.elsewhere.path(), "own.tag.xml")));

        // With no global tagfile, the block still writes one
        Run const only;
        BOOST_TEST(build(only, {"html"},
            "output: $OUT\noutput-tagfile: \"\"\n"
            "generator-options:\n"
            "  html:\n"
            "    output-tagfile: own.tag.xml\n").has_value());
        BOOST_TEST(only.wrote("own.tag.xml"));
    }

    void
    testEmptyValueTurnsOneGeneratorOff()
    {
        Run const run;
        BOOST_TEST(build(run, {"html", "adoc"},
            "output: $OUT\n"
            "generator-options:\n"
            "  html:\n"
            "    output-tagfile: \"\"\n").has_value());
        BOOST_TEST(!run.wrote("html/reference.tag.xml"));
        BOOST_TEST(run.wrote("adoc/reference.tag.xml"));
    }

    void
    run()
    {
        testDefaultIsNextToTheOutput();
        testRelativeValueKeepsItsFolder();
        testAbsoluteValue();
        testValueThatClimbsOut();
        testDiskDoesNotChangeThePlace();
        testEmptyGlobalValueWritesNone();
        testValueThatIsNotAString();
        testMultipageThatIsNotABoolean();
        testFolderInTheWay();
        testTagfileNamesThePageOfTheGenerator();
        testLinksFollowTheMultipageOfTheGenerator();
        testGeneratorOptionsWin();
        testEmptyValueTurnsOneGeneratorOff();
    }
};

TEST_SUITE(
    HandlebarsGeneratorTest,
    "clang.mrdocs.Generators.hbs.HandlebarsGenerator");

} // mrdocs::hbs
