//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/DomCorpus.hpp>
#include "../TestProject.hpp"
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <test_suite/test_suite.hpp>
#include <memory>
#include <string>

namespace mrdocs {

struct DomCorpusTest
{
    /*  `CorpusDrafts::commit` stores the changed copies and leaves the other symbols alone.

        A write to a copy after `commit` does not reach the corpus.
    */
    void
    testDraftsCommit()
    {
        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-dom-corpus-drafts", {}, reporter);
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"),
            "namespace lib {\n"
            "class widget {};\n"
            "class gadget {};\n"
            "}\n").has_value());
        Expected<Corpus> built = Corpus::build(project.config, reporter);
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        Corpus& corpus = *built;

        Expected<Symbol const&> const widgetSymbol =
            corpus.lookup("lib::widget");
        Expected<Symbol const&> const gadgetSymbol =
            corpus.lookup("lib::gadget");
        BOOST_TEST(widgetSymbol.has_value());
        BOOST_TEST(gadgetSymbol.has_value());
        MRDOCS_CHECK_OR(widgetSymbol && gadgetSymbol);
        SymbolID const widgetId = widgetSymbol->id;
        SymbolID const gadgetId = gadgetSymbol->id;
        Symbol const* const gadgetBefore = &*gadgetSymbol;

        std::shared_ptr<CorpusDrafts> const drafts =
            std::make_shared<CorpusDrafts>(corpus);
        Symbol* const widget = drafts->find(widgetId);
        Symbol* const gadget = drafts->find(gadgetId);
        BOOST_TEST(widget != nullptr);
        BOOST_TEST(gadget != nullptr);
        MRDOCS_CHECK_OR(widget && gadget);
        BOOST_TEST(drafts->find(widgetId) == widget);
        BOOST_TEST(widget != &*corpus.get(widgetId));
        widget->Anchor = "renamed";
        Symbol* const global = drafts->find(SymbolID::global);
        BOOST_TEST(global != nullptr);
        MRDOCS_CHECK_OR(global);
        global->Anchor = "root";

        drafts->commit();

        Optional<Symbol const&> const widgetAfter = corpus.get(widgetId);
        BOOST_TEST(widgetAfter.has_value());
        MRDOCS_CHECK_OR(widgetAfter);
        BOOST_TEST(widgetAfter->Anchor == "renamed");
        BOOST_TEST(&*widgetAfter != widget);
        BOOST_TEST(&*corpus.get(gadgetId) == gadgetBefore);
        BOOST_TEST(corpus.globalNamespace().Anchor == "root");
        BOOST_TEST(drafts->find(widgetId) == nullptr);

        widget->Anchor = "later";
        BOOST_TEST(widgetAfter->Anchor == "renamed");
    }

    void
    run()
    {
        testDraftsCommit();
    }
};

TEST_SUITE(
    DomCorpusTest,
    "clang.mrdocs.Metadata.DomCorpus");

} // mrdocs
