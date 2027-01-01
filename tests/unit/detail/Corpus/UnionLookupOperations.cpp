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
#include <mrdocs/detail/Corpus/Lookup.hpp>
#include <mrdocs/detail/Corpus/NameIndex.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include <mrdocs/detail/Corpus/UnionLookupOperations.hpp>
#include <test_suite/test_suite.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs {

using detail::CorpusLookupOperations;
using detail::NameNode;
using detail::UnionLookupOperations;
using detail::tagfile::TagfileIndex;

/*  The lookup over a project and a tagfile that declare the namespace `lib` together.

    The project is `projectSource` below, and the tagfile lists `lib` with the
    classes `base`, `error` and `mine`, and the function `swap`. It lists the
    class `app::unnamed` of the project too, with one more base.
*/
struct UnionLookupOperationsTest
{
    // The input of the project
    static constexpr std::string_view projectSource =
        "namespace lib {\n"
        "void retry();\n"
        "void swap(int);\n"
        "struct mine {};\n"
        "}\n"
        "namespace app {\n"
        "struct derived : lib::mine {};\n"
        "extern derived origin;\n"
        "struct unnamed : decltype(origin), lib::mine {};\n"
        "namespace L = lib;\n"
        "}\n";

    // The compounds of the tagfile
    static constexpr std::string_view tagfile =
        "<tagfile>\n"
        "<compound kind=\"namespace\"><name>lib</name>"
        "<filename>lib.html</filename>"
        "<member kind=\"function\"><type>void</type><name>swap</name>"
        "<anchorfile>lib.html</anchorfile><anchor>swap</anchor>"
        "<arglist>(char)</arglist></member></compound>\n"
        "<compound kind=\"struct\"><name>lib::base</name>"
        "<filename>base.html</filename>"
        "<member kind=\"function\"><type>void</type><name>inherited</name>"
        "<anchorfile>base.html</anchorfile><anchor>i</anchor>"
        "<arglist>()</arglist></member></compound>\n"
        "<compound kind=\"struct\"><name>lib::error</name>"
        "<filename>error.html</filename><base>lib::base</base>"
        "</compound>\n"
        "<compound kind=\"struct\"><name>lib::mine</name>"
        "<filename>mine.html</filename><base>lib::base</base>"
        "<member kind=\"function\"><type>void</type><name>show</name>"
        "<anchorfile>mine.html</anchorfile><anchor>s</anchor>"
        "<arglist>()</arglist></member></compound>\n"
        "<compound kind=\"struct\"><name>app::unnamed</name>"
        "<filename>unnamed.html</filename><base>lib::error</base>"
        "</compound>\n"
        "</tagfile>\n";

    // The reporter of the build, set to `fatal` so the run is quiet
    report::Reporter reporter;
    // The corpus built from `projectSource`
    std::optional<Corpus> corpus;
    // The index of the symbols of the corpus
    detail::NameIndex names;
    // The index of `tagfile`
    TagfileIndex files;

    /*  Build the corpus and fill the two indexes. */
    void
    build()
    {
        reporter.setMinimumLevel(report::Level::fatal);
        TestProject project =
            makeTestProject("mrdocs-union-lookup", {}, reporter);
        BOOST_TEST(mrdocs::files::writeFileText(
            mrdocs::files::appendPath(project.src.path(), "input.cpp"),
            projectSource).has_value());
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        config.logLevel = ConfigSchema::LogLevel::Fatal;
        Expected<Corpus> built = Corpus::build(config, reporter);
        BOOST_TEST(built.has_value());
        MRDOCS_CHECK_OR(built);
        corpus.emplace(*std::move(built));
        names.insert(corpus->globalNamespace(), *corpus);
        for (Symbol const& symbol: *corpus)
        {
            names.insert(symbol, *corpus);
        }
        BOOST_TEST(
            files.insert(tagfile, "https://lib.example/").has_value());
    }

    /*  Return what a name finds from the global namespace, as `S`, `E` or both and the qualified name. */
    std::string
    find(UnionLookupOperations const& source, std::string_view const name)
    {
        detail::LookupState<NameNode> state;
        NameNode const found =
            detail::resolveName(source, state, source.global(), name);
        if (!found)
        {
            return {};
        }
        return std::string(found.symbol() ? "S" : "") +
            (found.entry() ? "E " : " ") +
            detail::qualifiedName(source, found);
    }

    // A namespace the project and the tagfile open has the members of both,
    // the symbols first.
    void
    testMembersOfBoth(UnionLookupOperations const& source)
    {
        BOOST_TEST(find(source, "lib::retry") == "S lib::retry");
        BOOST_TEST(find(source, "lib::error") == "E lib::error");
        BOOST_TEST(find(source, "lib::missing") == "");
        BOOST_TEST(find(source, "app::L::error") == "E lib::error");
        // Each source lists one overload
        BOOST_TEST(find(source, "lib::swap(int)") == "S lib::swap");
        BOOST_TEST(find(source, "lib::swap(char)") == "E lib::swap");
        BOOST_TEST(find(source, "lib::swap") == "S lib::swap");

        detail::LookupState<NameNode> state;
        NameNode const lib =
            detail::resolveName(source, state, source.global(), "lib");
        BOOST_TEST(lib.symbol());
        detail::ParsedRefComponent component;
        component.Name = "swap";
        std::vector<NameNode> const found =
            source.visibleMembers(lib, component);
        BOOST_TEST(found.size() == 2);
        MRDOCS_CHECK_OR(found.size() == 2);
        BOOST_TEST(found[0].symbol());
        BOOST_TEST(!found[1].symbol());
        BOOST_TEST(found[1].entry());
    }

    // A record both list has the members and the bases of both, and a class
    // that derives from it reaches them.
    void
    testBasesOfBoth(UnionLookupOperations const& source)
    {
        BOOST_TEST(find(source, "lib::mine") == "S lib::mine");
        BOOST_TEST(find(source, "lib::mine::show") == "E lib::mine::show");
        BOOST_TEST(
            find(source, "lib::mine::inherited") == "E lib::base::inherited");
        BOOST_TEST(find(source, "app::derived::show") == "E lib::mine::show");
        BOOST_TEST(
            find(source, "app::derived::inherited") ==
            "E lib::base::inherited");
        BOOST_TEST(
            find(source, "lib::error::inherited") == "E lib::base::inherited");
    }

    // A base that names no symbol, `decltype(origin)`, is given empty and
    // in its place, before the other base of the project and the one of the
    // tagfile, and the lookup skips it and reads the others.
    void
    testBaseThatNamesNoSymbol(UnionLookupOperations const& source)
    {
        detail::LookupState<NameNode> state;
        NameNode const unnamed =
            detail::resolveName(source, state, source.global(), "app::unnamed");
        BOOST_TEST(unnamed.symbol());
        std::vector<detail::NodeAndText<NameNode>> bases;
        for (detail::NodeAndText<NameNode> const& base: source.bases(unnamed))
        {
            bases.push_back(base);
        }
        BOOST_TEST(bases.size() == 3);
        MRDOCS_CHECK_OR(bases.size() == 3);
        BOOST_TEST(!bases[0].node);
        BOOST_TEST(bases[0].text == "");
        BOOST_TEST(bases[1].node.symbol());
        BOOST_TEST(bases[1].text == "lib::mine");
        BOOST_TEST(!bases[2].node);
        BOOST_TEST(bases[2].text == "lib::error");

        std::vector<detail::NodeAndText<NameNode>> const& resolved =
            detail::cachedBaseClasses(source, state, unnamed);
        BOOST_TEST(resolved.size() == 2);
        BOOST_TEST(find(source, "app::unnamed::show") == "E lib::mine::show");
        BOOST_TEST(
            find(source, "app::unnamed::inherited") ==
            "E lib::base::inherited");
    }

    // The names an entry leads to are those of the tagfiles.
    void
    testEntriesLeadToEntries(UnionLookupOperations const& source)
    {
        detail::LookupState<NameNode> state;
        NameNode const error =
            detail::resolveName(source, state, source.global(), "lib::error");
        NameNode const around = source.parent(error);
        BOOST_TEST(!around.symbol());
        BOOST_TEST(around.entry() == detail::findByQualifiedName(files, "lib"));
        BOOST_TEST(!detail::resolveName(source, state, error, "retry"));
        BOOST_TEST(!detail::resolveName(source, state, error, "::lib::retry"));
        BOOST_TEST(detail::resolveName(source, state, error, "::lib::base"));
    }

    // The entry of a symbol is the one with its name, and a corpus with no
    // tagfile has none.
    void
    testEntryOf(UnionLookupOperations const& source)
    {
        CorpusLookupOperations const symbols(*corpus, names);
        auto const entryOf = [&](std::string_view const name)
        {
            Symbol const* const symbol = detail::findByQualifiedName(symbols, name);
            BOOST_TEST(symbol != nullptr);
            return source.entryOf(*symbol);
        };
        BOOST_TEST(entryOf("lib") == detail::findByQualifiedName(files, "lib"));
        BOOST_TEST(entryOf("lib::mine") == detail::findByQualifiedName(files, "lib::mine"));
        BOOST_TEST(!entryOf("lib::retry"));
        BOOST_TEST(source.entryOf(*symbols.global()) == files.global());

        TagfileIndex const empty;
        UnionLookupOperations const alone(symbols, empty);
        BOOST_TEST(!alone.entryOf(*symbols.global()));
        BOOST_TEST(find(alone, "lib::retry") == "S lib::retry");
        BOOST_TEST(find(alone, "lib::error") == "");
    }

    void
    run()
    {
        build();
        MRDOCS_CHECK_OR(corpus);
        UnionLookupOperations const both(
            CorpusLookupOperations(*corpus, names), files);
        testMembersOfBoth(both);
        testBasesOfBoth(both);
        testBaseThatNamesNoSymbol(both);
        testEntriesLeadToEntries(both);
        testEntryOf(both);
    }
};

TEST_SUITE(
    UnionLookupOperationsTest,
    "clang.mrdocs.detail.Corpus.UnionLookupOperations");

} // mrdocs
