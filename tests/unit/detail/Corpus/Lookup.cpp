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
#include <mrdocs/Support/Filesystem/Glob.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/detail/Corpus/Lookup.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs {

namespace {

/*  Build the XML of one `<member>` element of a tagfile, the element that
    lists a member of a compound.
*/
std::string
member(
    std::string_view kind,
    std::string_view type,
    std::string_view name,
    std::string_view anchorFile,
    std::string_view arglist = {})
{
    std::string result = "    <member kind=\"";
    result += kind;
    result += "\"><type>";
    result += type;
    result += "</type><name>";
    result += name;
    result += "</name><anchorfile>";
    result += anchorFile;
    result += "</anchorfile><anchor></anchor><arglist>";
    result += arglist;
    result += "</arglist></member>\n";
    return result;
}

/*  Build the XML of one `<compound>` element of a tagfile, the element
    that lists a class, struct, namespace or file.

    `body` is the concatenation of the members and `<base>` elements that the
    compound holds.
*/
std::string
compound(
    std::string_view kind,
    std::string_view name,
    std::string_view anchorFile,
    std::string_view body = {})
{
    std::string result = "  <compound kind=\"";
    result += kind;
    result += "\">\n    <name>";
    result += name;
    result += "</name>\n    <filename>";
    result += anchorFile;
    result += "</filename>\n";
    result += body;
    result += "  </compound>\n";
    return result;
}

} // (anon)

/*  The tests of `Corpus::resolve` and `Corpus::lookup` over a corpus and a tagfile. */
struct LookupTest
{
    /*  The setup of one test: the reporter, the scratch project, and the corpus built from them.

        `build` fills the last two.
    */
    struct Fixture
    {
        // The reporter the scratch project loads its configuration with and
        // the corpus is built with, which `build` sets to the `fatal` level
        // so the run is quiet. Most sources of the tests carry no doc
        // comments, and `warn-if-undocumented` is on by default
        // (`src/mrdocs/ConfigOptions.json`), so symbols such as
        // `proj::dup`, `proj::mywidget` and `ud::w` of `projectSource`,
        // where the source carries none, would otherwise be reported. The
        // library `lib` is not one of them: its symbols are left out by the
        // `exclude` glob, and a namespace is only warned about when
        // `warn-if-undocumented-namespace` is on, which it is not by
        // default (`src/mrdocs/ConfigOptions.json`).
        report::Reporter reporter;

        // The scratch project the corpus is built from, a `TestProject`
        // with a source directory that holds the
        // `input.cpp` that `build` writes and the `lib.tag` beside it: for
        // `projectSource`, that source defines the classes of `lib` and
        // `proj`.
        std::optional<TestProject> project;

        // The corpus built from `project`, in which the library `lib` is a
        // dependency that the tagfile documents: for the fixture of
        // `testCorpusBaseOfTagfileClass` below,
        // `found(*f.corpus, "proj", "mywidget::show")` is
        // `https://lib.example/widget.html`.
        std::optional<Corpus> corpus;
    };

    /*  The `SymbolID` of the symbol the qualified name `scope` names, or `SymbolID::global` when `scope` is empty.

        A name the corpus does not hold reports a test failure and gives the
        global ID.
    */
    static SymbolID
    contextOf(Corpus const& corpus, std::string_view const scope)
    {
        if (scope.empty())
        {
            return SymbolID::global;
        }
        Expected<Symbol const&> const context =
            corpus.lookup(SymbolID::global, scope);
        BOOST_TEST(context.has_value());
        MRDOCS_CHECK_OR(context, SymbolID::global);
        return context->id;
    }

    /*  Say what `reference` names when read in `scope`.

        It gives `"corpus:"` and the qualified name, the tagfile URL
        (`"<no URL>"` when the entry has none), or an empty string.

        `found(corpus, {}, "proj::dup")` is `"corpus:proj::dup"`.
    */
    static std::string
    found(
        Corpus const& corpus,
        std::string_view scope,
        std::string_view reference)
    {
        SymbolID const contextID = contextOf(corpus, scope);
        Expected<Corpus::Resolved> const res =
            corpus.resolve(contextID, reference);
        MRDOCS_CHECK_OR(res, {});
        if (res->fromTagfile())
        {
            return res->tagfileURL().value_or("<no URL>");
        }
        if (Optional<Symbol const&> symbol = res->symbol())
        {
            return "corpus:" + corpus.qualifiedName(*symbol);
        }
        return {};
    }

    /*  The URL a page of the output links the reference `reference` to,
        read in the scope `scope`: the URL of the tagfile entry when the
        lookup ends on an entry, the URL that `Corpus::tagfileURL`
        gives the symbol when it is a dependency,
        `"corpus:"` followed by the qualified name for a regular symbol,
        and the empty string when the name resolves to nothing.

        Unlike `found` above, it gives the URL that a page links for a
        dependency, not its `corpus:` name.
    */
    static std::string
    linked(
        Corpus const& corpus,
        std::string_view const scope,
        std::string_view const reference)
    {
        SymbolID const contextID = contextOf(corpus, scope);
        Expected<Corpus::Resolved> const res =
            corpus.resolve(contextID, reference);
        MRDOCS_CHECK_OR(res, {});
        if (res->fromTagfile())
        {
            return res->tagfileURL().value_or(std::string());
        }
        if (Optional<Symbol const&> symbol = res->symbol())
        {
            if (symbol->Extraction == ExtractionMode::Dependency)
            {
                return corpus.tagfileURL(*symbol).value_or(std::string());
            }
            return "corpus:" + corpus.qualifiedName(*symbol);
        }
        return {};
    }

    /*  The tagfile URL that `Corpus::resolve` gives `name` read in `context`, or nothing.
    */
    static std::optional<std::string>
    url(
        Corpus const& corpus,
        SymbolID const& context,
        std::string_view const name)
    {
        Expected<Corpus::Resolved> const res = corpus.resolve(context, name);
        if (res)
        {
            if (Optional<std::string> tagfileUrl = res->tagfileURL())
            {
                return *tagfileUrl;
            }
        }
        return std::nullopt;
    }

    /*  Build a corpus for one test from the C++ source `source` and the
        tagfile text `tagfileText`, and leave the project and the corpus in
        `f`.

        Every test gets the same configuration, and states only what it
        varies: the bundled cppreference tagfile off, the log level `fatal`
        and the base members of a class never inherited. The symbols that
        match the glob text `exclude` (by default `lib::**`, a
        `SymbolGlobPattern`) are not extracted,
        which is how the library `lib` becomes a dependency the corpus
        holds rather than a set of regular symbols. When
        `withTagfiles` is true, `lib.tag` is registered as an input tagfile
        under the base URL `https://lib.example/` through a `PathMapEntry`;
        when it is false, no
        tagfile is registered and `tagfileText` is not written at all.

        @param f The fixture to fill with the project and the corpus.
        @param source The C++ source written to `input.cpp`.
        @param tagfileText The tagfile text written to `lib.tag`.
        @param exclude The glob text of the symbols not to extract.
        @param withTagfiles Whether to write and register `lib.tag`.
        @param inlineMembers The `ConfigSchema::InlineNamespaceMembers`
        mode, which says how a member of an inline namespace is named.
    */
    static void
    build(
        Fixture& f,
        std::string_view const source,
        std::string_view const tagfileText,
        std::string_view const exclude = "lib::**",
        bool const withTagfiles = true,
        ConfigSchema::InlineNamespaceMembers const inlineMembers =
            ConfigSchema::InlineNamespaceMembers::Move)
    {
        f.reporter.setMinimumLevel(report::Level::fatal);
        f.project.emplace(makeTestProject("mrdocs-corpus-resolve", {}, f.reporter));
        TestProject& project = *f.project;
        std::string const root(project.src.path());
        BOOST_TEST(files::writeFileText(
            files::appendPath(root, "input.cpp"), source).has_value());
        std::string const tagfile = files::appendPath(root, "lib.tag");
        if (withTagfiles)
        {
            BOOST_TEST(files::writeFileText(tagfile, tagfileText).has_value());
        }
        Config& config = project.config;
        config.useCppreferenceTagfile = false;
        // A class holds no copy of what it inherits, as one derived from a
        // class that the corpus does not define
        config.inheritBaseMembers = ConfigSchema::BaseMemberInheritance::Never;
        config.inlineNamespaceMembers = inlineMembers;
        Expected<SymbolGlobPattern> glob = SymbolGlobPattern::create(exclude);
        BOOST_TEST(glob.has_value());
        MRDOCS_CHECK_OR(glob);
        config.excludeSymbols.push_back(*std::move(glob));
        if (withTagfiles)
        {
            config.inputTagfiles = {
                PathMapEntry{
                    files::makePosixStyle(tagfile), "https://lib.example/"}};
        }
        Expected<Corpus> corpus = Corpus::build(config, f.reporter);
        BOOST_TEST(corpus.has_value());
        MRDOCS_CHECK_OR(corpus);
        f.corpus.emplace(*std::move(corpus));
    }

    /*  Build a corpus of a project that includes the header of a library a tagfile documents.

        The header is outside the input directory, so what it declares is a
        dependency, while what `source` adds to `lib` is documented.

        @param f The fixture to fill with the project and the corpus.
        @param library The text of the header.
        @param source The C++ source that includes it.
        @param tagfileText The tagfile text written to `lib.tag`.
    */
    static void
    buildWithLibrary(
        Fixture& f,
        std::string_view const library,
        std::string_view const source,
        std::string_view const tagfileText)
    {
        ScopedTempDirectory const dir("mrdocs-corpus-resolve-lib");
        BOOST_TEST(static_cast<bool>(dir));
        std::string const header = files::makePosixStyle(
            files::appendPath(dir.path(), "lib.hpp"));
        BOOST_TEST(files::writeFileText(header, library).has_value());
        build(f, "#include \"" + header + "\"\n" + std::string(source),
            tagfileText, "none::**");
    }

    /*  The tagfile text that most tests build their corpus with.

        The value holds a `<tagfile>` that documents the library `lib`: the
        struct `lib::widget` with the member `show`, the structs
        `lib::node`, `lib::tderived` (base `proj::pbase`), `lib::tchild`
        (base `lib::tderived`), `lib::loop1` and `lib::loop2` (which name
        each other as bases), the primary template `lib::sn` and the
        specialization `lib::sn< lib::node >` with the member `sa`, the
        namespace `lib` with the typedefs `tcls` (of `proj::pcls`) and
        `tb` and `ta` (which name each other), and the struct `proj::dup`.
    */
    static std::string
    libraryTagfile()
    {
        std::string text = "<tagfile>\n";
        text += compound("struct", "lib::widget", "widget.html",
            member("function", "void", "show", "widget.html", "()"));
        text += compound("struct", "lib::node", "node.html");
        text += compound("struct", "lib::sn", "sn.html");
        text += compound("struct", "lib::sn&lt; lib::node &gt;", "sn_node.html",
            member("function", "void", "sa", "sn_node.html", "()"));
        text += compound("namespace", "lib", "lib.html",
            member("typedef", "proj::pcls", "tcls", "lib.html") +
            member("typedef", "ta", "tb", "lib.html") +
            member("typedef", "tb", "ta", "lib.html"));
        text += compound("struct", "lib::tderived", "tderived.html",
            "    <base>proj::pbase</base>\n");
        text += compound("struct", "lib::tchild", "tchild.html",
            "    <base>lib::tderived</base>\n");
        text += compound("struct", "lib::loop1", "loop1.html",
            "    <base>lib::loop2</base>\n");
        text += compound("struct", "lib::loop2", "loop2.html",
            "    <base>lib::loop1</base>\n");
        text += compound("struct", "proj::dup", "dup_lib.html");
        text += "</tagfile>\n";
        return text;
    }

    /*  The C++ source that most tests build a corpus from.

        It defines the library `lib` (`widget` with the member `show`,
        `node`, the template `sn` and its specialization `sn<node>`), the
        namespace `proj` (`dup`, `pbase`, `pcls`,
        `mywidget : lib::widget`, the aliases `LS = lib::sn<lib::node>` and
        `LS2 = LS`, the namespace alias `L = lib`, the using-declaration
        `using lib::widget`, and `n1`, `n2` and `n3`, which derive from
        `sn<node>` written in three ways), and the namespace `ud` (`using
        namespace lib`, `w : widget` and `w2 : sn<lib::node>`).

        Because `build` above leaves the symbols of `lib::**` out of the
        corpus, `lib` is a dependency that `libraryTagfile` above
        documents, while `proj` and `ud` are symbols with pages of their
        own. The tests exercise how a name of one reaches the other.
    */
    static constexpr std::string_view projectSource =
        "namespace lib {\n"
        "struct widget { void show(); };\n"
        "struct node {};\n"
        "template<class T> struct sn {};\n"
        "template<> struct sn<node> { void sa(); };\n"
        "}\n"
        "namespace proj {\n"
        "struct dup {};\n"
        "struct pbase { void bm(); };\n"
        "struct pcls { void pm(); };\n"
        "struct mywidget : lib::widget {};\n"
        "using LS = lib::sn<lib::node>;\n"
        "using LS2 = LS;\n"
        "namespace L = lib;\n"
        "using lib::widget;\n"
        "struct n1 : L::sn<L::node> {};\n"
        "struct n2 : lib::sn<lib::node> {};\n"
        "struct n3 : lib::sn<L::node> {};\n"
        "}\n"
        "namespace ud {\n"
        "using namespace lib;\n"
        "struct w : widget {};\n"
        "struct w2 : sn<lib::node> {};\n"
        "}\n";

    // A project with the class template `proj::box` and three forms of it
    static constexpr std::string_view boxSource =
        "namespace proj {\n"
        "struct a {};\n"
        "struct b {};\n"
        "template<class T> struct box { void prim(); };\n"
        "template<> struct box<a> { void sa(); };\n"
        "template<class T> struct box<T*> { void sp(); };\n"
        "template<class T> struct box<const T*> { void sc(); };\n"
        "}\n";

    // A project with `proj::box` and `proj::user`, a class that befriends
    // three members of `box`
    static constexpr std::string_view boxFriendSource =
        "namespace proj {\n"
        "struct a {};\n"
        "struct b {};\n"
        "template<class T> struct box { void prim(); };\n"
        "template<> struct box<a> { void sa(); };\n"
        "template<class T> struct box<T*> { void sp(); };\n"
        "struct user {\n"
        "    friend void box<a>::sa();\n"
        "    friend void box<b>::prim();\n"
        "    friend void box<b*>::sp();\n"
        "};\n"
        "}\n";

    /*  A class that derives from a class a tagfile lists has the members listed for that class.

        An example is `mywidget::show`.
    */
    void
    testCorpusBaseOfTagfileClass()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, "proj", "mywidget::show") ==
            "https://lib.example/widget.html");
    }

    /*  A typedef of the corpus that names a specialization the corpus does
        not hold looks in the specialization a tagfile lists, and so does a
        typedef of that typedef.
    */
    void
    testCorpusAliasOfTagfileType()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, "proj", "LS::sa") ==
            "https://lib.example/sn_node.html");
        BOOST_TEST(found(*f.corpus, "proj", "LS2::sa") ==
            "https://lib.example/sn_node.html");
    }

    /*  A base that names a specialization or a class by other names than the tagfile is looked in.

        The arguments are looked up where they are written, and a
        using-directive can bring the class in.

        Clang picks the specialization of the base, so `w2::sa` is found
        although only a using-directive brings the template in.
    */
    void
    testSpecializationThroughNames()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, "proj", "n2::sa") ==
            "https://lib.example/sn_node.html");
        BOOST_TEST(found(*f.corpus, "ud", "w::show") ==
            "https://lib.example/widget.html");
        BOOST_TEST(found(*f.corpus, "proj", "n1::sa") ==
            "https://lib.example/sn_node.html");
        BOOST_TEST(found(*f.corpus, "proj", "n3::sa") ==
            "https://lib.example/sn_node.html");
        BOOST_TEST(found(*f.corpus, "ud", "w2::sa") ==
            "https://lib.example/sn_node.html");
    }

    /*  A namespace alias and a using-declaration of the corpus lead to the
        namespace and the class a tagfile lists.
    */
    void
    testNamespaceAliasAndUsingDeclaration()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, "proj", "L::widget::show") ==
            "https://lib.example/widget.html");
        BOOST_TEST(found(*f.corpus, "proj", "widget::show") ==
            "https://lib.example/widget.html");
    }

    /*  `Corpus::lookup` searches the corpus alone, and `Corpus::resolve`
        searches the corpus and then the tagfiles.
    */
    void
    testLookupSearchesCorpusOnly()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        Expected<Symbol const&> const own = f.corpus->lookup("proj::dup");
        BOOST_TEST(own.has_value());
        Expected<Symbol const&> const listed = f.corpus->lookup("lib::tcls");
        BOOST_TEST(!listed.has_value());
        Expected<Corpus::Resolved> const entry = f.corpus->resolve("lib::tcls");
        BOOST_TEST(entry.has_value());
    }

    /*  A regular symbol wins over an entry of the tagfile with the same name, and a dependency does not hide one.
    */
    void
    testTies()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, "proj::dup") ==
            "corpus:proj::dup");
        BOOST_TEST(found(*f.corpus, {}, "lib::widget") ==
            "https://lib.example/widget.html");
        BOOST_TEST(found(*f.corpus, "proj", "mywidget") ==
            "corpus:proj::mywidget");
    }

    /*  A name with no template arguments gives the regular class
        template, not an instantiation of it that the corpus holds
        as a dependency under the same name.

        The input instantiates four class templates as base classes. Which
        instantiation comes before its template among the members of the
        global namespace depends on the source, so each template is named.
    */
    void
    testRegularMembersFirst()
    {
        Fixture f;
        build(f,
            "template <class T> struct a { void f(); };\n"
            "template <class T> struct b : a<T> { void g(); };\n"
            "template <class T> struct c : b<T*> { void h(); };\n"
            "template <class T> struct d { void i(); };\n"
            "struct first : a<int>, c<char> {};\n"
            "struct second : b<long>, d<int> {};\n",
            "<tagfile></tagfile>");
        MRDOCS_CHECK_OR(f.corpus);
        for (std::string_view const name: {
                 "a", "b", "c", "d", "a::f", "b::g", "c::h", "d::i"})
        {
            Expected<Symbol const&> const found = f.corpus->lookup(name);
            BOOST_TEST(found.has_value());
            BOOST_TEST((found &&
                found->Extraction == ExtractionMode::Regular));
        }
    }

    /*  Typedefs and bases that name each other name nothing, and the
        lookup ends.
    */
    void
    testCycles()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, "lib::ta::x") == "");
        BOOST_TEST(found(*f.corpus, {}, "lib::loop1::x") == "");
        BOOST_TEST(found(*f.corpus, {}, "lib::loop1") ==
            "https://lib.example/loop1.html");
    }

    /*  A name with template arguments picks the best match in the corpus:
        an explicit specialization with the arguments, the most specialized
        partial specialization that matches, or the primary template.

        The input is a corpus of `proj` with the class template `box`, the
        explicit specialization `box<a>` (member `sa`), the partial
        specializations `box<T*>` (member `sp`) and `box<const T*>` (member
        `sc`), and the primary template (member `prim`). The expected
        answers are the member of the match, and no link at all for a
        specialization with as many arguments that does not match.
    */
    void
    testBestSpecializationInCorpus()
    {
        Fixture f;
        build(f, boxSource, "<tagfile>\n</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        auto const has = [&](std::string_view reference)
        {
            return !found(*f.corpus, "proj", reference).empty();
        };
        BOOST_TEST(has("box<a>::sa"));
        BOOST_TEST(!has("box<b>::sa"));
        BOOST_TEST(has("box<b>::prim"));
        BOOST_TEST(!has("box<a>::prim"));
        BOOST_TEST(has("box<b*>::sp"));
        BOOST_TEST(!has("box<b*>::prim"));
        BOOST_TEST(has("box<const b*>::sc"));
        BOOST_TEST(!has("box<const b*>::sp"));
        // The corpus lookup alone gives the same answers
        Expected<Symbol const&> const plain =
            f.corpus->lookup(SymbolID::global, "proj::box<b>");
        BOOST_TEST(plain.has_value());
        MRDOCS_CHECK_OR(plain);
        BOOST_TEST(plain->asRecord().Template.has_value());
        BOOST_TEST(plain->asRecord().Template->Args.empty());
        Expected<Symbol const&> const plainSpec =
            f.corpus->lookup(SymbolID::global, "proj::box<a>");
        BOOST_TEST(plainSpec.has_value());
        MRDOCS_CHECK_OR(plainSpec);
        BOOST_TEST(plainSpec->asRecord().Template.has_value());
        BOOST_TEST(plainSpec->asRecord().Template->Args.size() == 1);
    }

    /*  An inline namespace that a tagfile also documents gives the members the tagfile lists.

        The input is a source with the class `mine` in the inline namespace
        `inlinelib::v2`, and a tagfile that documents `inlinelib::v2` with
        the class `gadget`, run once with the members moved and once with
        them kept. When they are moved, the corpus has `inlinelib::mine` and
        no `inlinelib::v2`. When they are kept, `mine` is named with the
        inline namespace and without it. The tagfile member
        `inlinelib::v2::gadget` is found both ways.
    */
    void
    testInlineNamespaceWithTagfileMembers()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        // The tagfile documents the inline namespace of the corpus, with a
        // member of its own under it
        std::string tagfile = "<tagfile>\n";
        tagfile += compound("namespace", "inlinelib", "namespaceinlinelib.html",
            "    <namespace>inlinelib::v2</namespace>\n");
        tagfile += compound("namespace", "inlinelib::v2", "nsv2.html",
            "    <class kind=\"class\">inlinelib::v2::gadget</class>\n");
        tagfile += compound("class", "inlinelib::v2::gadget", "gadget.html");
        tagfile += "</tagfile>\n";
        struct Case
        {
            Mode mode;
            // The qualified name the class of the inline namespace has,
            // which is the name it is documented under
            std::string_view mine;
        };
        for (Case const& e : {
            Case{Mode::Move, "inlinelib::mine"},
            Case{Mode::Keep, "inlinelib::v2::mine"}})
        {
            Fixture f;
            build(f, "namespace inlinelib {\n"
                "inline namespace v2 {\n"
                "struct mine {};\n"
                "}\n"
                "}\n", tagfile, "match::nothing", true, e.mode);
            MRDOCS_CHECK_OR(f.corpus);
            Corpus const& corpus = *f.corpus;

            bool const isKept = e.mode == Mode::Keep;
            Expected<Symbol const&> const withInline =
                corpus.lookup("inlinelib::v2::mine");
            Expected<Symbol const&> const withoutInline =
                corpus.lookup("inlinelib::mine");
            BOOST_TEST(withInline.has_value() == isKept);
            BOOST_TEST(withoutInline.has_value());
            if (withoutInline)
            {
                BOOST_TEST(corpus.qualifiedName(*withoutInline) == e.mine);
            }
            if (withInline && withoutInline)
            {
                BOOST_TEST(&*withInline == &*withoutInline);
            }
            BOOST_TEST(found(corpus, {}, "inlinelib::v2::mine") ==
                (isKept ? "corpus:" + std::string(e.mine) : std::string()));
            BOOST_TEST(found(corpus, {}, "inlinelib::mine") ==
                "corpus:" + std::string(e.mine));

            // The member the tagfile lists under the name of the inline
            // namespace is the one the name finds there
            BOOST_TEST(found(corpus, {}, "inlinelib::v2::gadget") ==
                "https://lib.example/gadget.html");

            BOOST_TEST(corpus.lookup("inlinelib::v2").has_value() == isKept);
        }
    }

    /*  A nested inline namespace that a tagfile also documents gives the members the tagfile lists.

        The input is a source with the classes `w` and `x` in the inline
        namespaces `lib::v1::v2` and `lib::v1`, and a tagfile that lists
        `lib::v1` with the function `lib::v1::t`, `lib::v1::v2` under it,
        and the class `lib::v1::v2::u`. When the members are moved, the
        corpus has `lib::w` and no `lib::v1`. When they are kept, `w` is
        named with the inline namespaces and without them. The tagfile
        function `lib::v1::t` is found both ways, and a name with the inline
        namespace twice, `lib::v1::v1::w`, names nothing.
    */
    void
    testNestedInlineNamespaceWithTagfileMembers()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        // The tagfile lists the outer inline namespace of `lib`, the inner
        // one under it, and a function of its own under the name of the
        // outer one
        std::string tagfile = "<tagfile>\n";
        tagfile += compound("namespace", "lib", "lib.html",
            "    <namespace>lib::v1</namespace>\n");
        tagfile += compound("namespace", "lib::v1", "nsv1.html",
            "    <namespace>lib::v1::v2</namespace>\n" +
            member("function", "void", "t", "nsv1.html", "()"));
        tagfile += compound("namespace", "lib::v1::v2", "nsv1v2.html",
            "    <class kind=\"class\">lib::v1::v2::u</class>\n");
        tagfile += compound("class", "lib::v1::v2::u", "u.html");
        tagfile += "</tagfile>\n";
        struct Case
        {
            Mode mode;
            // The qualified name the class of the inner inline namespace
            // has, which is the name it is documented under
            std::string_view w;
        };
        for (Case const& e : {
            Case{Mode::Move, "lib::w"},
            Case{Mode::Keep, "lib::v1::v2::w"}})
        {
            Fixture f;
            build(f, "namespace lib {\n"
                "inline namespace v1 {\n"
                "inline namespace v2 {\n"
                "struct w {};\n"
                "}\n"
                "struct x {};\n"
                "}\n"
                "}\n", tagfile, "match::nothing", true, e.mode);
            MRDOCS_CHECK_OR(f.corpus);
            Corpus const& corpus = *f.corpus;

            bool const isKept = e.mode == Mode::Keep;
            Expected<Symbol const&> const nested =
                corpus.lookup("lib::v1::v2::w");
            Expected<Symbol const&> const moved =
                corpus.lookup("lib::w");
            BOOST_TEST(nested.has_value() == isKept);
            BOOST_TEST(moved.has_value());
            if (moved)
            {
                BOOST_TEST(corpus.qualifiedName(*moved) == e.w);
            }
            if (nested && moved)
            {
                BOOST_TEST(&*nested == &*moved);
            }
            BOOST_TEST(found(corpus, {}, "lib::v1::v2::w") ==
                (isKept ? "corpus:" + std::string(e.w) : std::string()));
            BOOST_TEST(found(corpus, {}, "lib::w") ==
                "corpus:" + std::string(e.w));

            // The function the tagfile lists under the name of the outer
            // namespace is the one the name finds there
            BOOST_TEST(found(corpus, {}, "lib::v1::t") ==
                "https://lib.example/nsv1.html");

            BOOST_TEST(found(corpus, {}, "lib::v1::v1::w").empty());
            BOOST_TEST(found(corpus, {}, "lib::v2::v2::w").empty());
            BOOST_TEST(!corpus.lookup("lib::v1::v1::w").has_value());
            BOOST_TEST(!corpus.lookup("lib::v2::v2::w").has_value());
        }
    }

    /*  A tagfile that lists the members of an inline namespace under its
        name does not hide the symbols of the corpus of the same name,
        which have pages of their own.

        The input is a source with the class `mine`, the class `both` and
        the overloads `g(int)` and `f(double)` in the inline namespace
        `inlinelib::v2`, and a tagfile that lists under `inlinelib::v2` a
        `both` and a `gadget` class, the overload `g(int)` and the
        overload `f(int)`. A name without the inline namespace, such as
        `inlinelib::both`, always gives the symbol of the corpus. A name with
        it, such as `inlinelib::v2::both`, gives the same symbol when the
        members are kept, and the page of the tagfile when they are moved,
        since the corpus then has no `inlinelib::v2`.
    */
    void
    testTagfileEntriesUnderMovedInlineNamespace()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        // The tagfile lists the inline namespace of the corpus with the
        // members the corpus holds under the scope around it, another
        // overload of one of them, and a class of its own
        std::string tagfile = "<tagfile>\n";
        tagfile += compound("namespace", "inlinelib", "inlinelib.html",
            "    <namespace>inlinelib::v2</namespace>\n");
        tagfile += compound("namespace", "inlinelib::v2", "nsv2.html",
            "    <class kind=\"class\">inlinelib::v2::both</class>\n"
            "    <class kind=\"class\">inlinelib::v2::gadget</class>\n" +
            member("function", "void", "g", "nsv2.html", "(int)") +
            member("function", "void", "f", "nsv2.html", "(int)"));
        tagfile += compound("class", "inlinelib::v2::both", "both.html");
        tagfile += compound("class", "inlinelib::v2::gadget", "gadget.html");
        tagfile += "</tagfile>\n";
        struct Case
        {
            Mode mode;
            // The qualified name the class of the inline namespace has
            std::string_view both;
        };
        for (Case const& e : {
            Case{Mode::Move, "inlinelib::both"},
            Case{Mode::Keep, "inlinelib::v2::both"}})
        {
            Fixture f;
            build(f, "namespace inlinelib {\n"
                "inline namespace v2 {\n"
                "struct mine {};\n"
                "struct both {};\n"
                "void g(int);\n"
                "void f(double);\n"
                "}\n"
                "}\n", tagfile, "match::nothing", true, e.mode);
            MRDOCS_CHECK_OR(f.corpus);
            Corpus const& corpus = *f.corpus;

            bool const isKept = e.mode == Mode::Keep;
            auto const fromCorpus = [&](std::string_view const name)
            {
                std::string const result = found(corpus, {}, name);
                BOOST_TEST(result.starts_with("corpus:"));
                return result;
            };
            BOOST_TEST(fromCorpus("inlinelib::both") ==
                "corpus:" + std::string(e.both));
            // The tagfile page of a name with the inline namespace, empty
            // when the tagfile does not list the name
            for (auto const& [name, page]: {
                std::pair<std::string, std::string>
                    {"both", "https://lib.example/both.html"},
                {"g(int)", "https://lib.example/nsv2.html"},
                {"mine", ""}})
            {
                std::string const symbol = fromCorpus("inlinelib::" + name);
                BOOST_TEST(found(corpus, {}, "inlinelib::v2::" + name) ==
                    (isKept ? symbol : page));
            }
            // The tagfile lists `f(int)` alone
            std::string const fDouble = fromCorpus("inlinelib::f(double)");
            if (isKept)
            {
                BOOST_TEST(fromCorpus("inlinelib::v2::f(double)") == fDouble);
            }

            // The class only the tagfile lists links to its page
            BOOST_TEST(found(corpus, {}, "inlinelib::v2::gadget") ==
                "https://lib.example/gadget.html");

            // A namespace with members moved to the scope around it is
            // named once in a reference
            BOOST_TEST(found(corpus, {}, "inlinelib::v2::v2::mine").empty());
            BOOST_TEST(found(corpus, {}, "inlinelib::v2::v2::both").empty());
            BOOST_TEST(!corpus.lookup("inlinelib::v2::v2::mine").has_value());
        }
    }

    /*  A lookup returns the corpus `Symbol` a name resolves to, which is
        the symbol half of the `Corpus::Resolved` that `Corpus::resolve`
        returns; the other half is the tagfile entry. A name only a
        tagfile documents has no such symbol, which the lookup says, and
        the error of a lookup names the context it looked in when the name
        is a reference that nothing has, and names the parse when the name
        is no reference.

        The input is two corpora: one from a source with the class
        templates `proj::box` and an empty tagfile, and one from
        `projectSource` and `libraryTagfile`, where `lib::loop1` exists only
        in the tagfile. The expected results are
        that for each of the eight names of the first source the lookup
        succeeds exactly when the resolve does and both give the same
        symbol, that `lib::widget` is such a symbol even though the name
        comes from a tagfile entry, that `lib::loop1` resolves while the
        lookup fails with `'lib::loop1' is documented only by a tagfile
        and has no symbol in the corpus`, and that the lookup of `missing`
        and of `a b` fails naming the context `lib` and the parse.
    */
    void
    testLookupGivesTheCorpusSymbol()
    {
        Fixture f;
        build(f, boxSource, "<tagfile>\n</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        SymbolID const context = contextOf(corpus, "proj");
        std::string_view const names[] = {
            "box<a>::sa", "box<b>::sa", "box<b>::prim", "box<a>::prim",
            "box<b*>::sp", "box<b*>::prim", "box<const b*>::sc",
            "box<const b*>::sp"};
        for (std::string_view const name : names)
        {
            Expected<Symbol const&> const looked =
                corpus.lookup(context, name);
            Expected<Corpus::Resolved> const resolved =
                corpus.resolve(context, name);
            BOOST_TEST(looked.has_value() == resolved.has_value());
            if (looked && resolved)
            {
                BOOST_TEST(resolved->symbol().has_value());
                MRDOCS_CHECK_OR(resolved->symbol());
                BOOST_TEST(&*resolved->symbol() == &*looked);
            }
        }

        Fixture g;
        build(g, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(g.corpus);
        Corpus const& tagged = *g.corpus;

        // The tagfile documents `lib::widget`, a dependency of the corpus,
        // so the resolve ends on an entry that has a symbol
        Expected<Symbol const&> const dependency = tagged.lookup("lib::widget");
        Expected<Corpus::Resolved> const entry = tagged.resolve("lib::widget");
        BOOST_TEST(dependency.has_value());
        BOOST_TEST(entry.has_value());
        if (dependency && entry)
        {
            BOOST_TEST(entry->fromTagfile());
            MRDOCS_CHECK_OR(entry->symbol());
            BOOST_TEST(&*entry->symbol() == &*dependency);
        }

        // The tagfile lists `lib::loop1` alone, so the resolve succeeds
        // where the lookup has no symbol to give
        BOOST_TEST(tagged.resolve("lib::loop1").has_value());
        Expected<Symbol const&> const loop = tagged.lookup("lib::loop1");
        BOOST_TEST(!loop.has_value());
        if (!loop)
        {
            BOOST_TEST(loop.error().reason() ==
                "'lib::loop1' is documented only by a tagfile and has no "
                "symbol in the corpus");
        }

        // A name nothing has, or one that is no reference at all, is
        // reported with the scope the lookup started from, or with the
        // reason the reference could not be parsed
        SymbolID const lib = contextOf(tagged, "lib");
        Expected<Symbol const&> const missing = tagged.lookup(lib, "missing");
        BOOST_TEST(!missing.has_value());
        if (!missing)
        {
            BOOST_TEST(missing.error().reason() ==
                "Failed to find 'missing' from context 'lib'");
        }
        Expected<Symbol const&> const broken = tagged.lookup(lib, "a b");
        BOOST_TEST(!broken.has_value());
        if (!broken)
        {
            BOOST_TEST(broken.error().reason().starts_with(
                "Failed to parse 'a b'"));
        }
    }

    /*  An implicit instantiation comes from the template its arguments
        pick: the most specialized partial specialization that matches, or
        else the primary template. `box<b>` and `box<b*>` are the two
        implicit instantiations here: `box<a>` names the explicit
        specialization itself.

        The input is a source with `proj::box<a>`, `proj::box<b>` and
        `proj::box<b*>` reached from the friends of `proj::user`. The
        expected results are that the members of the templates of the two
        instantiations of the corpus are `prim` and `sp`, and that
        `proj::user`, which is no instantiation, comes from nothing.
    */
    void
    testGetTemplate()
    {
        Fixture f;
        build(f, boxFriendSource, "<tagfile>\n</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        // The name of the one member of the template an instantiation comes
        // from, which tells the templates apart
        auto const memberOfTemplate = [&](Symbol const& instantiation)
            -> std::string
        {
            Optional<Symbol const&> const source =
                corpus.getTemplate(instantiation);
            MRDOCS_CHECK_OR(source, "<none>");
            for (SymbolID const& id : allMembers(source->asRecord()))
            {
                if (Optional<Symbol const&> const member = corpus.get(id))
                {
                    return member->Name;
                }
            }
            return "<no member>";
        };
        std::vector<std::string> sources;
        for (Symbol const& symbol : corpus)
        {
            if (symbol.isRecord() &&
                symbol.Extraction == ExtractionMode::Dependency)
            {
                sources.push_back(memberOfTemplate(symbol));
            }
        }
        std::ranges::sort(sources);
        BOOST_TEST((sources == std::vector<std::string>{"prim", "sp"}));
        // A symbol that is no instantiation of a class template comes from
        // nothing
        Expected<Symbol const&> const user =
            corpus.lookup(SymbolID::global, "proj::user");
        BOOST_TEST(user.has_value());
        MRDOCS_CHECK_OR(user);
        BOOST_TEST(!corpus.getTemplate(*user).has_value());
    }

    /*  The tagfiles of Doxygen drop the default arguments of a template.
        A specialization that lists fewer arguments than the parameters,
        or a name that writes fewer, is matched on the arguments they
        share only when exactly one specialization matches; when two do, a
        reference to the template itself links the primary template and a
        member reached through it has no link.

        The input is a source with the class templates `lib::ser`,
        `lib::pr` and `lib::one`, each with a default argument, their
        specializations, and the aliases `proj::s1` and bases
        `proj::d1`, `proj::d2`. The expected results are that
        `s1::from_int` is found although the tagfile lists `ser<int>`
        while the name writes `ser<int, void>`, that `d2::same` is found
        although the name writes fewer arguments than the parameters, that
        `d1::ic` and `d1::il` have no link because two specializations
        differ only in the argument left out, and that `lib::pr<int>`
        links the primary template while its members have no link.
    */
    void
    testDefaultArgumentsAreGuessed()
    {
        Fixture f;
        std::string text = "<tagfile>\n";
        text += compound("struct", "lib::ser", "ser.html",
            "    <templarg>class T</templarg>\n"
            "    <templarg>class E</templarg>\n");
        text += compound("struct", "lib::ser&lt; int &gt;", "ser_int.html",
            member("function", "void", "from_int", "ser_int.html", "()"));
        text += compound("struct", "lib::pr", "pr.html",
            "    <templarg>class T</templarg>\n"
            "    <templarg>class U</templarg>\n");
        text += compound("struct", "lib::pr&lt; int, char &gt;", "pr_ic.html",
            member("function", "void", "ic", "pr_ic.html", "()"));
        text += compound("struct", "lib::pr&lt; int, long &gt;", "pr_il.html",
            member("function", "void", "il", "pr_il.html", "()"));
        text += compound("struct", "lib::one", "one.html",
            "    <templarg>class T</templarg>\n"
            "    <templarg>class U</templarg>\n");
        text += compound("struct", "lib::one&lt; T, T &gt;", "one_tt.html",
            "    <templarg>class T</templarg>\n" +
            member("function", "void", "same", "one_tt.html", "()"));
        text += "</tagfile>\n";
        build(f,
            "namespace lib {\n"
            "template<class T, class E = void> struct ser { };\n"
            "template<> struct ser<int> { void from_int(); };\n"
            "template<class T, class U = char> struct pr { };\n"
            "template<> struct pr<int, char> { void ic(); };\n"
            "template<> struct pr<int, long> { void il(); };\n"
            "template<class T, class U = T> struct one { };\n"
            "template<class T> struct one<T, T> { void same(); };\n"
            "}\n"
            "namespace proj {\n"
            "using s1 = lib::ser<int, void>;\n"
            "struct d1 : lib::pr<int> {};\n"
            "struct d2 : lib::one<int> {};\n"
            "}\n", text);
        MRDOCS_CHECK_OR(f.corpus);
        // The specialization lists `ser<int>`, the name writes the default
        BOOST_TEST(found(*f.corpus, "proj", "s1::from_int") ==
            "https://lib.example/ser_int.html");
        BOOST_TEST(found(*f.corpus, {}, "lib::ser<int, void>") ==
            "https://lib.example/ser_int.html");
        // The name writes fewer arguments than the parameters
        BOOST_TEST(found(*f.corpus, "proj", "d2::same") ==
            "https://lib.example/one_tt.html");
        // Two specializations differ only in the argument left out
        BOOST_TEST(found(*f.corpus, "proj", "d1::ic") == "");
        BOOST_TEST(found(*f.corpus, "proj", "d1::il") == "");
        // A reference to the template links the primary template, and a
        // member through that name is not a member of it
        BOOST_TEST(found(*f.corpus, {}, "lib::pr<int>") ==
            "https://lib.example/pr.html");
        BOOST_TEST(found(*f.corpus, {}, "lib::pr<int>::ic") == "");
        BOOST_TEST(found(*f.corpus, {}, "lib::pr<int>::il") == "");
    }

    /*  Doxygen writes an alias template as a typedef without parameters,
        and the target writes the parameters as names that stand for nothing
        in its scope. A single such name is taken as the parameter, and
        only when exactly one argument is written; with two names their order is not known, so no
        specialization is reached.

        The input is a tagfile that lists `lib::vec<T>` and `lib::pr<T, U>`,
        the specializations `lib::vec<int>` with the member `iv`, and
        `lib::pr<int, int>` with the member `ii`, the typedefs `lib::vec_alias` and `lib::pr_alias` with targets that use
        the names `T`, `A` and `B`, and the three bases `lib::d1`,
        `lib::d2` and `lib::d3` of `lib::vec_alias<int>`,
        `lib::pr_alias<int>` and `lib::pr_alias<int, int>`. The expected
        results are that `d1::iv` is found, because the one argument goes
        with the one name `T` of the target, while `d2::ii` and `d3::ii`
        have no link: `d2` writes one argument for the two names `A` and
        `B`, which cannot be assigned to them, and `d3` writes two
        arguments, but the tagfile does not say which of `A` and `B` comes
        first, so the two arguments cannot be mapped to them either.
    */
    void
    testAliasTemplateOfTagfile()
    {
        Fixture f;
        std::string text = "<tagfile>\n";
        text += compound("struct", "lib::vec", "vec.html",
            "    <templarg>class T</templarg>\n");
        text += compound("struct", "lib::vec&lt; int &gt;", "vec_int.html",
            member("function", "void", "iv", "vec_int.html", "()"));
        text += compound("struct", "lib::pr", "pr.html",
            "    <templarg>class T</templarg>\n"
            "    <templarg>class U</templarg>\n");
        text += compound("struct", "lib::pr&lt; int, int &gt;", "pr_ii.html",
            member("function", "void", "ii", "pr_ii.html", "()"));
        text += compound("namespace", "lib", "lib.html",
            member("typedef", "lib::vec&lt; T &gt;", "vec_alias", "lib.html") +
            member("typedef", "lib::pr&lt; A, B &gt;", "pr_alias", "lib.html"));
        text += compound("struct", "lib::d1", "d1.html",
            "    <base>lib::vec_alias&lt;int&gt;</base>\n");
        text += compound("struct", "lib::d2", "d2.html",
            "    <base>lib::pr_alias&lt;int&gt;</base>\n");
        text += compound("struct", "lib::d3", "d3.html",
            "    <base>lib::pr_alias&lt;int, int&gt;</base>\n");
        text += compound("struct", "lib::buffer", "buffer.html",
            "    <templarg>class T</templarg>\n"
            "    <templarg>int Size</templarg>\n");
        text += compound("struct", "lib::buffer&lt; int, sizeof(double) * 2 &gt;",
            "buffer_int.html",
            member("function", "void", "fill", "buffer_int.html", "()"));
        text += compound("namespace", "lib", "lib.html",
            member("typedef", "lib::buffer&lt; T, sizeof(double) * 2 &gt;",
                "buffer_alias", "lib.html"));
        text += compound("struct", "lib::d4", "d4.html",
            "    <base>lib::buffer_alias&lt;int&gt;</base>\n");
        text += "</tagfile>\n";
        build(f, "namespace proj { struct p {}; }\n", text);
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, "lib::d1::iv") ==
            "https://lib.example/vec_int.html");
        // One argument for two names the target leaves open: no link
        BOOST_TEST(found(*f.corpus, {}, "lib::d2::ii") == "");
        // The order of the two names is not in the tagfile, so no link
        // either
        BOOST_TEST(found(*f.corpus, {}, "lib::d3::ii") == "");
        // `double` is a keyword, so `T` is the only name left open
        BOOST_TEST(found(*f.corpus, {}, "lib::d4::fill") ==
            "https://lib.example/buffer_int.html");
    }

    /*  The order of the parameters of an alias template is not in a
        tagfile of Doxygen, so a target that uses two names in another
        order is not followed. Following it by the first appearance of the
        names would link `pair<int, char>` for `swapped<int, char>` that
        stands for `pair<char, int>`.

        The input is a tagfile that lists `lib::pair<A, B>`, the two
        specializations `lib::pair<char, int>` and `lib::pair<int, char>`,
        the typedef `lib::swapped` with the target `lib::pair<B, A>`, and
        the base `lib::d` of `lib::swapped<int, char>`. The expected
        result is that `d::ci` and `d::ic` both have no link: the typedef
        swaps the two arguments, and the tagfile does not say which name
        came first.
    */
    void
    testAliasTemplateOfReorderedParameters()
    {
        Fixture f;
        std::string text = "<tagfile>\n";
        text += compound("struct", "lib::pair", "pair.html",
            "    <templarg>class A</templarg>\n"
            "    <templarg>class B</templarg>\n");
        text += compound("struct", "lib::pair&lt; char, int &gt;", "pair_ci.html",
            member("function", "void", "ci", "pair_ci.html", "()"));
        text += compound("struct", "lib::pair&lt; int, char &gt;", "pair_ic.html",
            member("function", "void", "ic", "pair_ic.html", "()"));
        text += compound("namespace", "lib", "lib.html",
            member("typedef", "lib::pair&lt; B, A &gt;", "swapped", "lib.html"));
        text += compound("struct", "lib::d", "d.html",
            "    <base>lib::swapped&lt;int, char&gt;</base>\n");
        text += "</tagfile>\n";
        build(f, "namespace proj { struct p {}; }\n", text);
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, "lib::d::ci") == "");
        BOOST_TEST(found(*f.corpus, {}, "lib::d::ic") == "");
    }

    /*  An alias template with a type that names a template of its own name, in
        an outer scope, stands for that template. That is valid C++, as
        the alias is not visible in its own type-id, and it is how
        `pmr::vector` is written. Aliases that name each other, or a name
        that has no other declaration, stand for nothing, and the lookup
        ends.

        The input is a tagfile that lists `lib::vector<T>`, the typedef
        `lib::pmr::vector` with the target `vector<T>`, the pair of
        typedefs `lib::pmr::loopa` and `lib::pmr::loopb` with targets that are
        each other, and the typedefs `lib::box` and `self::box`. The
        expected results are that `d1::iget` is found, as the alias
        resolves to `lib::vector`, that `d3::bget` is found, as the alias
        at the outer scope resolves, and that `d2::get`, `d4::bget` and
        `lib::pmr::loopa<int>::get` have no link.
    */
    void
    testAliasTemplateCycles()
    {
        Fixture f;
        std::string text = "<tagfile>\n";
        text += compound("struct", "lib::vector", "vector.html",
            "    <templarg>class T</templarg>\n" +
            member("function", "void", "get", "vector.html", "()"));
        text += compound("struct", "lib::vector&lt; int &gt;", "vector_int.html",
            member("function", "void", "iget", "vector_int.html", "()"));
        text += compound("namespace", "lib::pmr", "pmr.html",
            member("typedef", "vector&lt; T &gt;", "vector", "pmr.html") +
            member("typedef", "loopb&lt; T &gt;", "loopa", "pmr.html") +
            member("typedef", "loopa&lt; T &gt;", "loopb", "pmr.html"));
        text += compound("struct", "lib::box", "box.html",
            "    <templarg>class T</templarg>\n" +
            member("function", "void", "bget", "box.html", "()"));
        text += compound("namespace", "lib", "lib.html",
            member("typedef", "lib::box&lt; T &gt;", "box", "lib.html"));
        text += compound("namespace", "self", "self.html",
            member("typedef", "self::box&lt; T &gt;", "box", "self.html"));
        text += compound("struct", "lib::d1", "d1.html",
            "    <base>lib::pmr::vector&lt; int &gt;</base>\n");
        text += compound("struct", "lib::d2", "d2.html",
            "    <base>lib::pmr::loopa&lt; int &gt;</base>\n");
        text += compound("struct", "lib::d3", "d3.html",
            "    <base>lib::box&lt; int &gt;</base>\n");
        text += compound("struct", "lib::d4", "d4.html",
            "    <base>self::box&lt; int &gt;</base>\n");
        text += "</tagfile>\n";
        build(f, "namespace proj { struct p {}; }\n", text);
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, "lib::d1::iget") ==
            "https://lib.example/vector_int.html");
        BOOST_TEST(found(*f.corpus, {}, "lib::d2::get") == "");
        BOOST_TEST(found(*f.corpus, {}, "lib::d3::bget") ==
            "https://lib.example/box.html");
        BOOST_TEST(found(*f.corpus, {}, "lib::d4::bget") == "");
        BOOST_TEST(found(*f.corpus, {}, "lib::pmr::loopa<int>::get") ==
            "");
    }

    /*  A member of a class a library alias template stands for has the
        page a tagfile gives the member of the specialization, whether the
        lookup reaches it through the alias template or by the name of the
        specialization.

        The input is a source with the class template `lib::vector`, its
        partial specialization `lib::vector<bool, A>` and the alias
        template `lib::vec_of<T>`, and a tagfile that documents them. The
        expected results are that `lib::vector<bool>::flip`,
        `app::vb::flip` and `lib::vec_of<bool>::flip` all have the URL of
        `lib::vector<bool, A>`, the specialization the alias resolves to.
    */
    void
    testMemberThroughAliasTemplateOfLibrary()
    {
        Fixture f;
        std::string text = "<tagfile>\n";
        text += compound("class", "lib::vector", "vector.html",
            "    <templarg>class T</templarg>\n"
            "    <templarg>class A</templarg>\n" +
            member("function", "void", "push_back", "vector.html", "()"));
        text += compound("class", "lib::vector&lt; bool, A &gt;",
            "vector_bool.html",
            "    <templarg>class A</templarg>\n" +
            member("function", "void", "flip", "vector_bool.html", "()"));
        text += compound("namespace", "lib", "lib.html",
            member("typedef", "vector&lt; T &gt;", "vec_of", "lib.html"));
        text += "</tagfile>\n";
        build(f,
            "namespace lib {\n"
            "template<class T, class A = int> class vector { public: void push_back(); };\n"
            "template<class A> class vector<bool, A> { public: void flip(); };\n"
            "template<class T> using vec_of = vector<T>;\n"
            "}\n"
            "namespace app {\n"
            "using vb = lib::vec_of<bool>;\n"
            "struct user { lib::vector<bool> v; lib::vec_of<bool> w; };\n"
            "}\n", text);
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(linked(*f.corpus, {}, "lib::vector<bool>::flip") ==
            "https://lib.example/vector_bool.html");
        BOOST_TEST(linked(*f.corpus, "app", "vb::flip") ==
            "https://lib.example/vector_bool.html");
        BOOST_TEST(linked(*f.corpus, {}, "lib::vec_of<bool>::flip") ==
            "https://lib.example/vector_bool.html");
    }

    /*  The public lookup returns the URL a tagfile gives any name it
        lists: a name only it documents, a dependency of the corpus, and a
        regular symbol. It returns nothing for a symbol no
        tagfile lists and for a name found nowhere.

        The input is the corpus of `projectSource`, where the project
        documents `proj::mywidget` and `proj::dup`, with the library
        tagfile, which documents `lib::widget`, `lib::loop1` and
        `proj::dup`. The expected results are a URL for
        `lib::loop1`, for `lib::widget` (from the global scope and from
        the context of `proj::mywidget`, for its inherited member `show`)
        and for `proj::dup`, which is not from the tagfile, since it is
        regular, and nothing for `proj::mywidget`, which no tagfile
        lists, and for `proj::nothing`, which nothing documents.
    */
    void
    testPublicLookup()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;

        // A symbol of the corpus no tagfile lists: nothing
        Expected<Symbol const&> const member = corpus.lookup("proj::mywidget");
        BOOST_TEST(member.has_value());
        MRDOCS_CHECK_OR(member);
        BOOST_TEST(!url(corpus, SymbolID::global, "proj::mywidget").has_value());

        // A regular symbol the tagfile lists: the page of
        // the tagfile, on a result that is not from the tagfile
        Expected<Corpus::Resolved> const dup = corpus.resolve("proj::dup");
        BOOST_TEST(dup.has_value());
        MRDOCS_CHECK_OR(dup);
        Optional<Symbol const&> const dupSymbol = dup->symbol();
        BOOST_TEST(dupSymbol.has_value());
        MRDOCS_CHECK_OR(dupSymbol);
        BOOST_TEST(dupSymbol->Extraction == ExtractionMode::Regular);
        BOOST_TEST(!dup->fromTagfile());
        Optional<std::string> const dupURL = dup->tagfileURL();
        BOOST_TEST(dupURL ==
            Optional<std::string>("https://lib.example/dup_lib.html"));
        BOOST_TEST(corpus.tagfileURL(*dupSymbol) == dupURL);

        // A name only the tagfile lists
        std::optional<std::string> const listed =
            url(corpus, SymbolID::global, "lib::loop1");
        BOOST_TEST(listed.has_value());
        MRDOCS_CHECK_OR(listed);
        BOOST_TEST(*listed == "https://lib.example/loop1.html");

        // A dependency the corpus holds, which the tagfile documents
        Expected<Symbol const&> const dependency =
            corpus.lookup(SymbolID::global, "lib::widget");
        BOOST_TEST(dependency.has_value());
        MRDOCS_CHECK_OR(dependency);
        BOOST_TEST(dependency->Extraction == ExtractionMode::Dependency);
        std::optional<std::string> const widget =
            url(corpus, SymbolID::global, "lib::widget");
        BOOST_TEST(widget.has_value());
        MRDOCS_CHECK_OR(widget);
        BOOST_TEST(*widget == "https://lib.example/widget.html");

        // From a context: `show` is a member of the dependency
        // `lib::widget`, which the tagfile documents
        std::optional<std::string> const inherited =
            url(corpus, member->id, "show");
        BOOST_TEST(inherited.has_value());
        MRDOCS_CHECK_OR(inherited);
        BOOST_TEST(*inherited == "https://lib.example/widget.html");

        // A name neither the corpus nor the tagfile documents
        BOOST_TEST(!url(corpus, SymbolID::global, "proj::nothing").has_value());
    }

    /*  A corpus with no tagfiles of its own has no tagfile URL for
        anything: a regular symbol, a dependency and a
        name no symbol has all come back as nothing.

        The input is the corpus of `projectSource` built with the library
        excluded (`lib::**`), which leaves `lib::widget` a dependency the
        corpus holds but no tagfile documents. The expected result is that
        `proj::mywidget`, `lib::widget` and `proj::nothing` all have no
        URL.
    */
    void
    testPublicLookupWithoutTagfiles()
    {
        Fixture f;
        build(f, projectSource, {}, "lib::**", false);
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;

        BOOST_TEST(!url(corpus, SymbolID::global, "proj::mywidget").has_value());

        // No tagfile lists the dependency, so it has no URL either
        Expected<Symbol const&> const widget =
            corpus.lookup(SymbolID::global, "lib::widget");
        BOOST_TEST(widget.has_value());
        MRDOCS_CHECK_OR(widget);
        BOOST_TEST(widget->Extraction == ExtractionMode::Dependency);
        BOOST_TEST(!url(corpus, SymbolID::global, "lib::widget").has_value());

        BOOST_TEST(!url(corpus, SymbolID::global, "proj::nothing").has_value());
    }

    /*  An entry of a tagfile that has no usable anchor file gives no URL,
        whether the corpus holds the name as a dependency or not at all.

        The input is the corpus of `projectSource` with a tagfile that
        lists `lib::widget`, a dependency of the corpus, and `lib::nofile`,
        both with an empty anchor file. The expected results are that the
        resolve of `lib::widget` ends on the tagfile entry, that the entry
        has no URL to give, and that neither name has a URL.
    */
    void
    testPublicLookupURLLessEntry()
    {
        Fixture f;
        // The tagfile lists `lib::widget`, a dependency of the corpus, and
        // `lib::nofile` with no anchor file at all
        std::string tagfile = "<tagfile>\n";
        tagfile += compound("struct", "lib::widget", "");
        tagfile += compound("struct", "lib::nofile", "");
        tagfile += "</tagfile>\n";
        build(f, projectSource, tagfile);
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;

        // The URL-less entry is the node the lookup reaches, and it has no
        // URL to give
        Expected<Corpus::Resolved> const res = corpus.resolve("lib::widget");
        BOOST_TEST(res.has_value());
        MRDOCS_CHECK_OR(res);
        BOOST_TEST(res->fromTagfile());
        BOOST_TEST(!res->tagfileURL().has_value());

        BOOST_TEST(!url(corpus, SymbolID::global, "lib::widget").has_value());
        BOOST_TEST(!url(corpus, SymbolID::global, "lib::nofile").has_value());
    }

    /*  The inline namespace `lib::v3` is in the corpus in every setting,
        and a reference names it, and every member it holds, with or
        without it.

        The input is a source with the class `lib::plain` in `lib`, and
        the class `lib::v3::widget` and the function `lib::v3::f` in the
        inline namespace `lib::v3`, built once per `InlineNamespaceMembers`
        setting. When the members are kept or copied, `lib::v3::widget` and
        `lib::widget` name one symbol. When they are moved, `lib::widget`
        names it, and `lib::v3` names nothing.
    */
    void
    testInlineNamespace()
    {
        using Mode = ConfigSchema::InlineNamespaceMembers;
        std::string_view const source =
            "namespace lib {\n"
            "/** A class of the namespace around the inline one. */\n"
            "struct plain {};\n"
            "inline namespace v3 {\n"
            "/** A class of the inline namespace. */\n"
            "struct widget { void show(); };\n"
            "/** A function of the inline namespace. */\n"
            "void f();\n"
            "}\n"
            "}\n";
        struct Expected
        {
            Mode mode;
            // The qualified name the class of the inline namespace has,
            // which is the name it is documented under
            std::string_view widget;
        };
        for (Expected const& e : {
            Expected{Mode::Move, "lib::widget"},
            Expected{Mode::Keep, "lib::v3::widget"},
            Expected{Mode::Copy, "lib::v3::widget"}})
        {
            Fixture f;
            build(f, source, {}, "match::nothing", false, e.mode);
            MRDOCS_CHECK_OR(f.corpus);
            std::string const widget = "corpus:" + std::string(e.widget);
            std::string const f1 = found(*f.corpus, {}, "lib::f");
            BOOST_TEST(found(*f.corpus, {}, "lib::widget") == widget);
            BOOST_TEST(f1.starts_with("corpus:"));
            bool const isMoved = e.mode == Mode::Move;
            BOOST_TEST(found(*f.corpus, {}, "lib::v3") ==
                (isMoved ? "" : "corpus:lib::v3"));
            BOOST_TEST(found(*f.corpus, {}, "lib::v3::widget") ==
                (isMoved ? "" : widget));
            BOOST_TEST(found(*f.corpus, {}, "lib::v3::f") ==
                (isMoved ? "" : f1));
            // The class of the namespace around it is not the same symbol
            BOOST_TEST(found(*f.corpus, {}, "lib::plain") ==
                "corpus:lib::plain");
        }
    }

    /*  A reference into a deep chain of classes nested in one another,
        with bases that name nothing, is resolved once: the lookup of the
        classes around the reference does not repeat the lookup of the
        classes inside them.

        The input is a tagfile with thirteen classes `ns::A0::A1::...`,
        each with three bases `ns::X0`, `ns::X1` and `ns::X2` that no
        tagfile entry documents. The expected results are that a name
        under the deepest class has no link, and that the class
        `ns::A0::A1` is found in its page.

        Every base is searched once: the bases that `visited` already holds are
        not read again.
    */
    void
    testDeeplyNestedClasses()
    {
        constexpr int depth = 12;
        std::string text = "<tagfile>\n";
        std::string nested = "ns";
        for (int i = 0; i <= depth; ++i)
        {
            nested += "::A";
            nested += std::to_string(i);
            text += compound("struct", nested, "a.html",
                "    <base>ns::X0</base>\n"
                "    <base>ns::X1</base>\n"
                "    <base>ns::X2</base>\n");
        }
        text += compound("namespace", "ns", "ns.html");
        text += "</tagfile>\n";
        Fixture f;
        build(f, "namespace proj { struct p {}; }\n", text);
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, nested + "::missing") == "");
        BOOST_TEST(found(*f.corpus, {}, "ns::A0::A1") ==
            "https://lib.example/a.html");
    }

    /*  A corpus that moves into another variable still resolves the names
        of its symbols and the names its tagfiles list. The index of the
        corpus and the index of its tagfiles hold references into the
        storage they were built from, which the move must keep valid.

        The input is the corpus of `projectSource` with the library
        tagfile, moved into a local and then assigned over the corpus of a
        second fixture. The expected results are that before and after
        each move the three names (`proj::mywidget`, its inherited
        `mywidget::show` and the tagfile-only `lib::loop1`) give the same
        answers, and that a corpus that was moved from is still valid and
        takes a corpus again.
    */
    void
    testCorpusMove()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        // A name of a symbol, a name of a dependency that a tagfile
        // documents, and a name only a tagfile lists
        BOOST_TEST(found(*f.corpus, "proj", "mywidget") ==
            "corpus:proj::mywidget");
        BOOST_TEST(found(*f.corpus, "proj", "mywidget::show") ==
            "https://lib.example/widget.html");
        BOOST_TEST(found(*f.corpus, {}, "lib::loop1") ==
            "https://lib.example/loop1.html");

        Corpus moved = std::move(*f.corpus);
        f.corpus.reset();

        BOOST_TEST(found(moved, "proj", "mywidget") ==
            "corpus:proj::mywidget");
        BOOST_TEST(found(moved, "proj", "mywidget::show") ==
            "https://lib.example/widget.html");
        BOOST_TEST(found(moved, {}, "lib::loop1") ==
            "https://lib.example/loop1.html");
        BOOST_TEST(found(moved, "proj", "L::widget::show") ==
            "https://lib.example/widget.html");

        // The same names resolve when the corpus moves into one that was
        // built before, with its own symbols and tagfiles replaced
        Fixture g;
        build(g, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(g.corpus);
        *g.corpus = std::move(moved);
        BOOST_TEST(found(*g.corpus, "proj", "mywidget") ==
            "corpus:proj::mywidget");
        BOOST_TEST(found(*g.corpus, "proj", "mywidget::show") ==
            "https://lib.example/widget.html");
        BOOST_TEST(found(*g.corpus, {}, "lib::loop1") ==
            "https://lib.example/loop1.html");

        // A corpus that was moved from is valid: it takes a corpus again,
        // and resolves its names
        moved = std::move(*g.corpus);
        BOOST_TEST(found(moved, "proj", "mywidget") ==
            "corpus:proj::mywidget");
        BOOST_TEST(found(moved, {}, "lib::loop1") ==
            "https://lib.example/loop1.html");
    }

    /*  A name with template arguments that no compound of a tagfile carries
        is read from the entries alone, so the pick of a specialization is
        never handed a node with a missing entry half.

        The input is a source where the library `lib` declares the class
        template `box` and the specialization `box<int>`, and `proj::d`
        derives from `lib::box<int>`, and a tagfile that lists the namespace
        `lib` with the member `f` and no `lib::box`. Every symbol keeps its
        page, so the library is a set of symbols of the corpus rather than a
        set of dependencies.

        The expected answers for the name `lib::box<int>` are the class
        `lib::box`, with arguments the tagfile does not list, and no URL:
        no page of the tagfile documents the specialization.

        The name that follows the scope is written with the arguments of the
        specialization, so it is searched in the entries of the tagfiles: a
        symbol of the corpus with that name would end the search with no entry.
    */
    void
    testSpecializationWithoutTagfileEntry()
    {
        Fixture f;
        build(
            f,
            "namespace lib {\n"
            "template<class T> struct box {};\n"
            "template<> struct box<int> { void g(); };\n"
            "}\n"
            "namespace proj {\n"
            "struct d : lib::box<int> {};\n"
            "}\n",
            "<tagfile>\n" +
                compound("namespace", "lib", "lib.html",
                    member("function", "void", "f", "lib.html", "()")) +
                "</tagfile>\n",
            "");
        MRDOCS_CHECK_OR(f.corpus);
        Expected<Symbol const&> const boxInt =
            f.corpus->lookup("lib::box<int>");
        BOOST_TEST(boxInt.has_value());
        MRDOCS_CHECK_OR(boxInt);
        BOOST_TEST(f.corpus->qualifiedName(*boxInt) == "lib::box");
        BOOST_TEST(!f.corpus->tagfileURL(*boxInt).has_value());
    }

    /*  A lookup from a context that is no scope starts in the scope around it.

        The input is a source with a library `lib` that holds the class `widget`
        with the member `show(int)`, and a namespace `proj` that holds the
        overloads `show(double)` and `show(char)` and the using-declaration
        `using lib::widget;`. The expected results are that the name `show`,
        looked up from the context of the using-declaration, names the
        overload set `proj::show` of the namespace around it, that the same
        name looked up from the context of that overload set names the
        overload set again, and that the name `widget::show` from the
        using-declaration still reaches `lib::widget::show`.

        A using-declaration and an overload set hold member IDs, but neither is
        a scope that a qualified name can name, so a lookup from either reads
        the scope around it.
    */
    void
    testLookupFromNonScopeContext()
    {
        Fixture f;
        build(
            f,
            "namespace lib {\n"
            "struct widget { void show(int); };\n"
            "}\n"
            "namespace proj {\n"
            "void show(double);\n"
            "void show(char);\n"
            "using lib::widget;\n"
            "}\n",
            {},
            "match::nothing",
            false);
        MRDOCS_CHECK_OR(f.corpus);

        // The using-declaration is no scope, so the name `show` is read in
        // the namespace around it
        Symbol const& usingDecl = *f.corpus->lookup("proj::widget");
        BOOST_TEST(usingDecl.Kind == SymbolKind::Using);
        Symbol const& overloadSet = *f.corpus->lookup("proj::show");
        BOOST_TEST(overloadSet.Kind == SymbolKind::Overloads);
        Expected<Corpus::Resolved> const res =
            f.corpus->resolve(usingDecl.id, "show");
        MRDOCS_CHECK_OR(res);
        Optional<Symbol const&> const named = res->symbol();
        BOOST_TEST(named.has_value());
        if (named)
        {
            BOOST_TEST(&*named == &overloadSet);
        }

        // A reference that steps through the using-declaration reaches the
        // class it introduces
        Expected<Corpus::Resolved> const stepped =
            f.corpus->resolve(usingDecl.id, "widget::show");
        MRDOCS_CHECK_OR(stepped);
        Optional<Symbol const&> const member = stepped->symbol();
        BOOST_TEST(member.has_value());
        if (member)
        {
            BOOST_TEST(f.corpus->qualifiedName(*member) ==
                "lib::widget::show");
        }

        // The overload set is no scope either, so the name is read in the
        // namespace around it, where it names the overload set again
        Expected<Corpus::Resolved> const fromOverloads =
            f.corpus->resolve(overloadSet.id, "show");
        MRDOCS_CHECK_OR(fromOverloads);
        Optional<Symbol const&> const again = fromOverloads->symbol();
        BOOST_TEST(again.has_value());
        if (again)
        {
            BOOST_TEST(&*again == &overloadSet);
        }
    }

    /*  A dependency of the corpus that a tagfile lists keeps
        both: the resolve gives the symbol and the entry of the tagfile.

        The input is a source with a library `lib`, which the `exclude` glob
        leaves out, holds the class `error`, and a tagfile that lists
        `lib::error` on the page `error.html`. The expected results are
        that the resolve of `lib::error` has the symbol of the corpus, is
        from the tagfile, and has the URL of `error.html`.

        A doc comment such as `@throws lib::error` reads the ID of the symbol
        from the resolve, while the link reads the URL of the entry.
    */
    void
    testDependencyKeepsItsEntry()
    {
        Fixture f;
        build(f,
            "namespace lib {\n"
            "struct error {};\n"
            "}\n"
            "namespace proj {\n"
            "void f(lib::error);\n"
            "}\n",
            "<tagfile>\n" +
                compound("struct", "lib::error", "error.html") +
                "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Expected<Corpus::Resolved> const res = f.corpus->resolve("lib::error");
        BOOST_TEST(res.has_value());
        MRDOCS_CHECK_OR(res);
        BOOST_TEST(res->symbol().has_value());
        BOOST_TEST(res->fromTagfile());
        BOOST_TEST(res->tagfileURL() ==
            Optional<std::string>("https://lib.example/error.html"));
    }

    /*  A member a record declares hides a member of the same name in its base, an enumerator of an unnamed enum included.

        The input is the source `struct B { int x; }; struct R : B { enum
        { x }; };` in `proj`, and a tagfile that lists the same pair as
        `lib::B`, with the variable `x` at `b.html`, and `lib::R`, with the
        base `lib::B` and the enumerator `x` at `r.html`. The expected
        results are the enumerator for `proj::R::x` and `lib::R::x`, and
        the variable of the base for `proj::B::x` and `lib::B::x`.

        An enumerator of an unnamed enum is a member of the class around the
        enum, so the base is never read.
    */
    void
    testMemberHidesBaseMember()
    {
        Fixture f;
        std::string text = "<tagfile>\n";
        text += compound("struct", "lib::B", "b.html",
            member("variable", "int", "x", "b.html"));
        text += compound("struct", "lib::R", "r.html",
            "    <base>lib::B</base>\n" +
            member("enumvalue", "", "x", "r.html"));
        text += "</tagfile>\n";
        build(f,
            "namespace proj {\n"
            "struct B { int x; };\n"
            "struct R : B { enum { x }; };\n"
            "}\n",
            text);
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, "proj::R::x") ==
            "corpus:proj::R::<unnamed enum>::x");
        BOOST_TEST(found(*f.corpus, {}, "proj::B::x") == "corpus:proj::B::x");
        BOOST_TEST(found(*f.corpus, {}, "lib::R::x") ==
            "https://lib.example/r.html");
        BOOST_TEST(found(*f.corpus, {}, "lib::B::x") ==
            "https://lib.example/b.html");
    }

    /*  A walk in the tagfiles stays in the tagfiles.

        A base class a tagfile names but does not list gives no member, even
        when the corpus holds a class of that name with the member.

        The class of the corpus with that name is another class.
    */
    void
    testTagfileWalkStaysInTagfiles()
    {
        Fixture f;
        build(f, projectSource, libraryTagfile());
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, {}, "lib::tderived::bm") == "");
        BOOST_TEST(found(*f.corpus, {}, "proj::pbase::bm") ==
            "corpus:proj::pbase::bm");
    }

    /*  The template an implicit instantiation comes from is a symbol of the
        corpus, whatever a tagfile lists under the same name.

        The input is `boxFriendSource` above, the source of `testGetTemplate`, with a tagfile
        that lists `proj::box` and its partial specialization `proj::box<
        T * >` on pages of their own. The expected result is that the
        members of the templates of the two instantiations of the corpus
        are still `prim` and `sp`.
    */
    void
    testGetTemplateWithTagfile()
    {
        Fixture f;
        std::string text = "<tagfile>\n";
        text += compound("struct", "proj::box", "box.html",
            "    <templarg>class T</templarg>\n" +
            member("function", "void", "prim", "box.html", "()"));
        text += compound("struct", "proj::box&lt; T * &gt;", "box_ptr.html",
            "    <templarg>class T</templarg>\n" +
            member("function", "void", "sp", "box_ptr.html", "()"));
        text += "</tagfile>\n";
        build(f, boxFriendSource, text);
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::vector<std::string> sources;
        for (Symbol const& symbol : corpus)
        {
            if (!symbol.isRecord() ||
                symbol.Extraction != ExtractionMode::Dependency)
            {
                continue;
            }
            Optional<Symbol const&> const source =
                corpus.getTemplate(symbol);
            BOOST_TEST(source.has_value());
            MRDOCS_CHECK_OR_CONTINUE(source);
            for (SymbolID const& id : allMembers(source->asRecord()))
            {
                if (Optional<Symbol const&> const member = corpus.get(id))
                {
                    sources.push_back(member->Name);
                    break;
                }
            }
        }
        std::ranges::sort(sources);
        BOOST_TEST((sources == std::vector<std::string>{"prim", "sp"}));
    }

    /*  A base class the tagfiles list without the name gives way to the
        next base class, which the corpus holds with it.

        The input is a source with a class `proj::d` that derives from `lib::tb`,
        which the `exclude` glob leaves out and a tagfile lists with the
        member `other` only, and then from `proj::cb`, which holds the
        member `m`. The expected results are that `d::m` is the member of
        `proj::cb` and that `d::other` has the URL the tagfile gives it.
    */
    void
    testBaseBacktracking()
    {
        Fixture f;
        build(f,
            "namespace lib {\n"
            "struct tb {};\n"
            "}\n"
            "namespace proj {\n"
            "struct cb { void m(); };\n"
            "struct d : lib::tb, cb {};\n"
            "}\n",
            "<tagfile>\n" +
                compound("struct", "lib::tb", "tb.html",
                    member("function", "void", "other", "tb.html", "()")) +
                "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, "proj", "d::m") == "corpus:proj::cb::m");
        BOOST_TEST(found(*f.corpus, "proj", "d::other") ==
            "https://lib.example/tb.html");
    }

    /*  A name read inside a reference never goes on in a tagfile, even
        when a base class of the record it is read in lacks the name in the
        corpus and a tagfile lists it.

        The input is a source with a class `proj::d` that derives from `lib::tb`,
        which the `exclude` glob leaves out and a tagfile lists with the
        member `T`. The class `proj::d::in` holds the alias
        `using T = T;`, which names the global `proj::T`, and
        `proj::d` holds the class template `box` with the member `m`. The
        reference `box<in::T>::m` reads the alias for its template argument,
        and the other declaration of `T` that the alias names is looked for
        in `proj::d`, where the base `lib::tb` lacks `T` in the corpus. The
        expected result is the member `m` of the corpus, not a walk of the
        reference in the entry of `lib::tb`.

        Only the members that a walk step looks up for the reference itself go
        on in the next source. A lookup of an argument or of the target of an
        alias stays in the corpus.
    */
    void
    testArgumentsStayInTheCorpus()
    {
        Fixture f;
        build(f,
            "namespace lib {\n"
            "struct tb {};\n"
            "}\n"
            "namespace proj {\n"
            "struct T {};\n"
            "struct d : lib::tb {\n"
            "    struct in { using T = T; };\n"
            "    template <class U> struct box { void m(); };\n"
            "};\n"
            "}\n",
            "<tagfile>\n" +
                compound("struct", "lib::tb", "tb.html",
                    "    <class kind=\"struct\">lib::tb::T</class>\n") +
                compound("struct", "lib::tb::T", "tb_t.html",
                    member("function", "void", "m", "tb_t.html", "()")) +
                "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, "proj::d", "box<in::T>::m") ==
            "corpus:proj::d::box::m");
    }

    /*  An unqualified name the corpus does not find goes on in the scope
        of the tagfiles with the name of the context, and a name the
        tagfiles list there hides a dependency of the corpus in a scope
        further out.

        The input is two sources with a namespace `app` that writes `@ref socket`,
        and a tagfile that lists the namespace `app` and its class
        `app::socket`. The first source holds no other `socket`, and the
        second holds the global `socket`, which the `exclude` glob leaves
        out. The expected results are that `socket` read in `app` has the
        URL of `app_socket.html` in both, and that `::socket` read in `app`
        is the global class of the second.
    */
    void
    testContinuesInTagfileScope()
    {
        std::string text = "<tagfile>\n";
        text += compound("namespace", "app", "app.html",
            "    <class kind=\"struct\">app::socket</class>\n");
        text += compound("struct", "app::socket", "app_socket.html");
        text += "</tagfile>\n";

        Fixture alone;
        build(alone, "namespace app {\nvoid f();\n}\n", text);
        MRDOCS_CHECK_OR(alone.corpus);
        BOOST_TEST(found(*alone.corpus, "app", "socket") ==
            "https://lib.example/app_socket.html");

        Fixture outer;
        build(outer,
            "struct socket {};\n"
            "namespace app {\nvoid f(socket);\n}\n",
            text, "socket");
        MRDOCS_CHECK_OR(outer.corpus);
        BOOST_TEST(found(*outer.corpus, "app", "socket") ==
            "https://lib.example/app_socket.html");
        BOOST_TEST(found(*outer.corpus, "app", "::socket") == "corpus:socket");
    }

    // A specialization the project declares does not stand for the template
    // when the reference writes no arguments: `lib::hash::prim` is the
    // member of the template a tagfile lists, and `lib::us::a` is no member
    // of the template, only of `lib::us<lib::Node>`.
    //
    // # Complexity
    //
    // One build.
    void
    testNameWithoutArgumentsIsTheTemplate()
    {
        Fixture f;
        buildWithLibrary(f,
            "namespace lib {\n"
            "struct Node {};\n"
            "template<class T> struct hash { void prim(); };\n"
            "template<class T> struct hash<T*> { void ptr(); };\n"
            "template<class T> struct us {};\n"
            "template<> struct us<Node> { void a(); };\n"
            "}\n",
            "/// A class\nstruct mine {};\n"
            "/// A hash\ntemplate<> struct lib::hash<mine*> {};\n",
            "<tagfile>\n" +
            compound("struct", "lib::Node", "node.html") +
            compound("struct", "lib::hash", "hash.html",
                "    <templarg>class T</templarg>\n" +
                member("function", "void", "prim", "hash.html", "()")) +
            compound("struct", "lib::hash&lt; T * &gt;", "hashp.html",
                "    <templarg>class T</templarg>\n" +
                member("function", "void", "ptr", "hashp.html", "()")) +
            compound("struct", "lib::us", "us.html") +
            compound("struct", "lib::us&lt; Node &gt;", "usn.html",
                member("function", "void", "a", "usn.html", "()")) +
            "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const base = "https://lib.example/";
        BOOST_TEST(found(corpus, {}, "lib::hash") == base + "hash.html");
        BOOST_TEST(found(corpus, {}, "lib::hash::prim") == base + "hash.html");
        BOOST_TEST(found(corpus, {}, "lib::hash::ptr") == "");
        BOOST_TEST(
            found(corpus, {}, "lib::hash<mine*>") == "corpus:lib::hash");
        BOOST_TEST(found(corpus, {}, "lib::hash<mine*>::ptr") == "");
        BOOST_TEST(
            found(corpus, {}, "lib::hash<int*>::ptr") == base + "hashp.html");
        BOOST_TEST(found(corpus, {}, "lib::us::a()") == "");
        BOOST_TEST(
            found(corpus, {}, "lib::us<lib::Node>::a()") == base + "usn.html");
    }

    // The better overload is the answer, whichever source holds it, and the
    // symbol is when the two are equal, or when it is documented and only
    // the qualifiers of the function differ.
    //
    // # Complexity
    //
    // One build.
    void
    testBetterOverloadOfEitherSource()
    {
        Fixture f;
        buildWithLibrary(f,
            "namespace lib {\n"
            "struct a {};\nstruct b {};\n"
            "template<class T> struct box { void g(char); };\n"
            "}\n",
            "namespace lib {\n/// A swap\nvoid swap(a&, a&);\n}\n"
            "/// A box\ntemplate<> struct lib::box<int> {\n"
            "/// A function\nvoid g(int);\n};\n"
            "namespace proj {\n"
            "/// A function\ntemplate<class T> void t(char);\n"
            "/// A class\nstruct k {\n"
            "/// A function\nvoid get() const;\n"
            "/// A function\ntemplate<class T> void as() const;\n};\n}\n",
            "<tagfile>\n" +
            compound("namespace", "lib", "lib.html",
                member("function", "void", "swap", "lib.html",
                    "(b &amp;x, b &amp;y)")) +
            compound("namespace", "proj", "proj.html",
                member("function", "void", "t", "proj.html", "(char)")) +
            compound("struct", "proj::k", "k.html",
                member("function", "void", "get", "k.html", "()") +
                member("function", "void", "as", "k.html", "()")) +
            compound("struct", "lib::a", "a.html") +
            compound("struct", "lib::b", "b.html") +
            compound("struct", "lib::box", "box.html",
                member("function", "void", "g", "box.html", "(char)")) +
            "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const base = "https://lib.example/";
        BOOST_TEST(found(corpus, "lib", "swap(b&, b&)") == base + "lib.html");
        BOOST_TEST(found(corpus, "lib", "swap(a&, a&)") == "corpus:lib::swap");
        BOOST_TEST(found(corpus, "lib", "swap") == "corpus:lib::swap");
        BOOST_TEST(
            found(corpus, {}, "lib::box::g(char)") == base + "box.html");
        BOOST_TEST(
            found(corpus, {}, "lib::box<int>::g(int)") ==
            "corpus:lib::box::g");
        BOOST_TEST(
            found(corpus, {}, "proj::t<int>(char)") == "corpus:proj::t");
        BOOST_TEST(
            found(corpus, {}, "proj::k::get()") == "corpus:proj::k::get");
        BOOST_TEST(
            found(corpus, {}, "proj::k::get() const") ==
            "corpus:proj::k::get");
        BOOST_TEST(
            found(corpus, {}, "proj::k::as<int>()") == "corpus:proj::k::as");
    }

    // The members of `lib::pw<lib::Node>` are those of the specialization a
    // tagfile lists, whatever other instantiation of `lib::pw` the corpus
    // holds.
    //
    // # Complexity
    //
    // Two builds.
    void
    testMembersOfListedSpecialization()
    {
        std::string const source =
            "namespace lib {\n"
            "struct Node {};\n"
            "template<class T> struct pw { void m(); };\n"
            "template<> struct pw<Node> { void m(); };\n"
            "}\n"
            "using al = lib::pw<lib::Node>;\n"
            "struct y3 : lib::pw<lib::Node> {};\n";
        std::string const text = "<tagfile>\n" +
            compound("struct", "lib::Node", "node.html") +
            compound("struct", "lib::pw", "pw.html",
                member("function", "void", "m", "pw.html", "()")) +
            compound("struct", "lib::pw&lt; Node &gt;", "pwnode.html",
                member("function", "void", "m", "pwnode.html", "()")) +
            "</tagfile>\n";
        std::string const base = "https://lib.example/";
        for (std::string const other: {"", "struct y4 : lib::pw<int> {};\n"})
        {
            Fixture f;
            // The instantiation comes first, so a lookup that takes any
            // symbol of the template meets it
            std::size_t const end = source.find("using al");
            build(f, source.substr(0, end) + other + source.substr(end), text);
            MRDOCS_CHECK_OR(f.corpus);
            Corpus const& corpus = *f.corpus;
            BOOST_TEST(found(corpus, {}, "y3::m") == base + "pwnode.html");
            BOOST_TEST(found(corpus, {}, "al::m") == base + "pwnode.html");
            BOOST_TEST(
                found(corpus, {}, "lib::pw<lib::Node>::m") ==
                base + "pwnode.html");
            BOOST_TEST(
                found(corpus, {}, "lib::pw<int>::m") == base + "pw.html");
        }
    }

    // The arguments a tagfile lists name the classes of its library: the
    // `Node` of `lib::pw< Node >` is `lib::Node`, and a class `::Node` of
    // the project is another one. A global class of a third library, such as
    // `sockad`, is the one both write.
    //
    // # Complexity
    //
    // One build.
    void
    testArgumentOfTheProjectIsNoneOfTheLibrary()
    {
        Fixture f;
        buildWithLibrary(f,
            "struct sockad {};\n"
            "namespace lib {\n"
            "struct Node {};\n"
            "template<class T> struct pw { void m(); };\n"
            "}\n",
            "/// A class\nstruct Node {};\n"
            "struct q : lib::pw<Node> {};\n"
            "struct r : lib::pw<lib::Node> {};\n"
            "void z(sockad);\n",
            "<tagfile>\n" +
            compound("struct", "lib::Node", "node.html") +
            compound("struct", "lib::pw", "pw.html",
                member("function", "void", "m", "pw.html", "()")) +
            compound("struct", "lib::pw&lt; Node &gt;", "pwnode.html",
                member("function", "void", "m", "pwnode.html", "()")) +
            compound("struct", "lib::pw&lt; sockad &gt;", "pws.html",
                member("function", "void", "m", "pws.html", "()")) +
            "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const base = "https://lib.example/";
        BOOST_TEST(found(corpus, {}, "lib::pw<Node>") == base + "pw.html");
        BOOST_TEST(found(corpus, {}, "lib::pw<::Node>::m") == base + "pw.html");
        BOOST_TEST(found(corpus, {}, "q::m") == base + "pw.html");
        BOOST_TEST(
            found(corpus, {}, "lib::pw<lib::Node>") == base + "pwnode.html");
        BOOST_TEST(
            found(corpus, {}, "lib::pw<lib::Node>::m") ==
            base + "pwnode.html");
        BOOST_TEST(found(corpus, "lib", "pw<Node>::m") == base + "pwnode.html");
        BOOST_TEST(found(corpus, {}, "r::m") == base + "pwnode.html");
        BOOST_TEST(
            found(corpus, {}, "lib::pw<sockad>::m") == base + "pws.html");
    }

    // A specialization a tagfile lists for a class of the project is the
    // answer for it, when the tagfile writes the class with its scope. A name
    // with no scope can be a class of the library the tagfile leaves out.
    //
    // # Complexity
    //
    // Three builds.
    void
    testListedSpecializationForClassOfTheProject()
    {
        std::string const tagfile = "<tagfile>\n" +
            compound("struct", "hi::hash", "hash.html",
                member("function", "void", "get", "hash.html", "()")) +
            compound("struct", "hi::hash&lt; low::gadget &gt;", "hashg.html",
                member("function", "void", "special", "hashg.html", "()")) +
            compound("struct", "hi::hash&lt; widget &gt;", "hashw.html",
                member("function", "void", "special", "hashw.html", "()")) +
            "</tagfile>\n";
        std::string const base = "https://lib.example/";
        std::string const library =
            "namespace hi { template<class T> struct hash { void get(); }; }\n";
        std::string const gadget =
            "/// A class\nstruct widget {};\n"
            "namespace low {\n/// A class\nstruct gadget {};\n}\n";
        std::string const uses =
            "namespace low {\n"
            "/// A class\nstruct D : hi::hash<gadget> {};\n"
            "/// An alias\nusing A = hi::hash<gadget>;\n}\n";
        auto const check = [&](Corpus const& corpus, bool const hasUses)
        {
            BOOST_TEST(
                found(corpus, {}, "hi::hash<low::gadget>") ==
                base + "hashg.html");
            BOOST_TEST(
                found(corpus, {}, "hi::hash<low::gadget>::special") ==
                base + "hashg.html");
            BOOST_TEST(
                found(corpus, "low", "hi::hash<gadget>::special") ==
                base + "hashg.html");
            // The tagfile can mean a `hi::widget` it does not list
            BOOST_TEST(
                found(corpus, {}, "hi::hash<widget>") == base + "hash.html");
            if (hasUses)
            {
                BOOST_TEST(
                    found(corpus, {}, "low::A::special") ==
                    base + "hashg.html");
                BOOST_TEST(
                    found(corpus, {}, "low::D::special") ==
                    base + "hashg.html");
            }
        };
        {
            Fixture f;
            buildWithLibrary(f, library, gadget + uses, tagfile);
            MRDOCS_CHECK_OR(f.corpus);
            check(*f.corpus, true);
        }
        {
            Fixture f;
            build(f, library + gadget + uses, tagfile, "hi::**");
            MRDOCS_CHECK_OR(f.corpus);
            check(*f.corpus, true);
        }
        {
            Fixture f;
            build(f, gadget, tagfile, "hi::**");
            MRDOCS_CHECK_OR(f.corpus);
            check(*f.corpus, false);
        }
    }

    // A function that is no template is no answer for a name with template
    // arguments, however well its parameters match.
    //
    // # Complexity
    //
    // Two builds.
    void
    testArgumentsNameNoPlainFunction()
    {
        std::string const source =
            "namespace lib {\nstruct b;\n"
            "/// A function\nvoid get(char);\n"
            "/// A function\nvoid two(char);\n"
            "/// A function\nvoid two(int);\n"
            "/// A function\ntemplate<class T> void mix(T);\n"
            "/// A function\nvoid mix(char);\n}\n";
        Fixture f;
        build(f, source,
            "<tagfile>\n" +
            compound("namespace", "lib", "lib.html",
                member("function", "void", "get", "get.html", "(T x)") +
                member("function", "void", "get&lt; b &gt;", "getb.html",
                    "(b x)")) +
            "</tagfile>\n", "none::**");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const base = "https://lib.example/";
        BOOST_TEST(
            found(corpus, {}, "lib::get<lib::b>(lib::b)") ==
            base + "getb.html");
        BOOST_TEST(
            found(corpus, {}, "lib::get<int>(int)") == base + "get.html");
        BOOST_TEST(found(corpus, {}, "lib::get<int>") == base + "get.html");
        BOOST_TEST(found(corpus, {}, "lib::get(char)") == "corpus:lib::get");
        BOOST_TEST(found(corpus, {}, "lib::get") == "corpus:lib::get");

        Fixture alone;
        build(alone, source, {}, "none::**", false);
        MRDOCS_CHECK_OR(alone.corpus);
        BOOST_TEST(found(*alone.corpus, {}, "lib::get<int>") == "");
        BOOST_TEST(found(*alone.corpus, {}, "lib::two<int>") == "");
        BOOST_TEST(
            found(*alone.corpus, {}, "lib::mix<int>") == "corpus:lib::mix");
        BOOST_TEST(
            found(*alone.corpus, {}, "lib::mix<int>(char)") ==
            "corpus:lib::mix");
    }

    // The entries of `f(int x)` and `f(long x)` are two overloads, each
    // with a parameter named `x`.
    //
    // # Complexity
    //
    // One build.
    void
    testOverloadWithNamedLongParameter()
    {
        Fixture f;
        build(f, "namespace lib {}\n",
            "<tagfile>\n" +
            compound("namespace", "lib", "lib.html",
                member("function", "void", "f", "fint.html", "(int x)") +
                member("function", "void", "f", "flong.html", "(long x)") +
                member("function", "void", "f", "fshort.html",
                    "(unsigned short x=0)") +
                member("function", "void", "g", "gint.html", "(int x=0)") +
                member("function", "void", "g", "gshort.html",
                    "(short x=0)")) +
            "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const base = "https://lib.example/";
        BOOST_TEST(found(corpus, {}, "lib::f(int)") == base + "fint.html");
        BOOST_TEST(found(corpus, {}, "lib::f(long)") == base + "flong.html");
        BOOST_TEST(
            found(corpus, {}, "lib::f(unsigned short)") ==
            base + "fshort.html");
        BOOST_TEST(found(corpus, {}, "lib::g(short)") == base + "gshort.html");
    }

    // The `X5` of the entry `lib::sub::tr< X5 >` is the class of `lib::sub`,
    // and not the one of `lib`, for a corpus that has neither.
    //
    // # Complexity
    //
    // One build.
    void
    testArgumentIsTheNearestListedClass()
    {
        Fixture f;
        build(f, "namespace lib { namespace sub { struct s; } }\n",
            "<tagfile>\n" +
            compound("struct", "lib::X5", "x5.html") +
            compound("struct", "lib::Y", "y.html") +
            compound("struct", "lib::sub::X5", "subx5.html") +
            compound("struct", "lib::sub::tr", "tr.html") +
            compound("struct", "lib::sub::tr&lt; X5 &gt;", "trx5.html",
                member("function", "void", "m", "trx5.html", "()")) +
            compound("struct", "lib::d", "d.html",
                "    <base>sub::tr&lt; X5 &gt;</base>\n") +
            compound("struct", "lib::e", "e.html",
                "    <base>sub::tr&lt; sub::X5 &gt;</base>\n") +
            compound("struct", "lib::sub::tr&lt; Y &gt;", "try.html") +
            compound("struct", "lib::sub::tr&lt; ext::Z &gt;", "trz.html") +
            "</tagfile>\n", "none::**");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const base = "https://lib.example/";
        BOOST_TEST(
            found(corpus, {}, "lib::sub::tr<lib::X5>") == base + "tr.html");
        BOOST_TEST(
            found(corpus, "lib", "sub::tr<X5>") == base + "tr.html");
        BOOST_TEST(
            found(corpus, {}, "lib::sub::tr<lib::sub::X5>") ==
            base + "trx5.html");
        BOOST_TEST(
            found(corpus, "lib::sub", "tr<X5>") == base + "trx5.html");
        BOOST_TEST(
            found(corpus, {}, "lib::sub::tr<lib::Y>") == base + "try.html");
        // The base of `lib::d` has the `X5` of `lib`
        BOOST_TEST(found(corpus, {}, "lib::d::m") == "");
        BOOST_TEST(found(corpus, {}, "lib::e::m") == base + "trx5.html");
        // Nothing lists `ext::Z`, so the text decides
        BOOST_TEST(
            found(corpus, {}, "lib::sub::tr<ext::Z>") == base + "trz.html");
    }

    // A specialization the project declares has its own members and bases,
    // and none of those a tagfile lists for the template. A specialization
    // of the library that the tagfile does not list keeps them, since the
    // page of the template is the nearest one.
    //
    // # Complexity
    //
    // One build.
    void
    testMembersOfDeclaredSpecialization()
    {
        Fixture f;
        buildWithLibrary(f,
            "namespace lib {\n"
            "struct bb { void inh(); };\n"
            "template<class T> struct box : bb { void tprim(); };\n"
            "template<class T> struct nl { static int max(); };\n"
            "template<> struct nl<int> { static int max(); };\n"
            "}\n",
            "/// A box\ntemplate<> struct lib::box<int> {\n"
            "/// A function\nvoid get();\n};\n"
            "struct d : lib::box<int> {};\n"
            "struct e : lib::nl<int> {};\n",
            "<tagfile>\n" +
            compound("struct", "lib::bb", "bb.html",
                member("function", "void", "inh", "bb.html", "()")) +
            compound("struct", "lib::box", "box.html",
                "    <base>lib::bb</base>\n" +
                member("function", "void", "tprim", "box.html", "()")) +
            compound("struct", "lib::nl", "nl.html",
                member("function", "int", "max", "nl.html", "()")) +
            "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const base = "https://lib.example/";
        BOOST_TEST(
            found(corpus, {}, "lib::box<int>::get") == "corpus:lib::box::get");
        BOOST_TEST(found(corpus, {}, "lib::box<int>::tprim") == "");
        BOOST_TEST(found(corpus, {}, "lib::box<int>::inh") == "");
        BOOST_TEST(found(corpus, {}, "d::get") == "corpus:lib::box::get");
        BOOST_TEST(found(corpus, {}, "d::tprim") == "");
        BOOST_TEST(found(corpus, {}, "d::inh") == "");
        BOOST_TEST(found(corpus, {}, "lib::box::tprim") == base + "box.html");
        BOOST_TEST(found(corpus, {}, "lib::box::inh") == base + "bb.html");
        BOOST_TEST(found(corpus, {}, "e::max") == base + "nl.html");
    }

    // Spaces around punctuation do not count, and a space between two words
    // does: `map< char const *, int >` lists the arguments of
    // `map<char const*, int>`, and `unsignedint` is no `unsigned int`.
    //
    // # Complexity
    //
    // O(1): a fixed number of short texts.
    void
    testSameIgnoringOptionalSpaces()
    {
        using detail::isSameIgnoringOptionalSpaces;
        BOOST_TEST(isSameIgnoringOptionalSpaces("", ""));
        BOOST_TEST(isSameIgnoringOptionalSpaces("  ", ""));
        BOOST_TEST(isSameIgnoringOptionalSpaces("int", " int "));
        BOOST_TEST(isSameIgnoringOptionalSpaces(
            " char const *, int ", "char const*, int"));
        BOOST_TEST(isSameIgnoringOptionalSpaces("unsigned  int", "unsigned int"));
        BOOST_TEST(isSameIgnoringOptionalSpaces("box< int > >", "box<int>>"));
        BOOST_TEST_NOT(
            isSameIgnoringOptionalSpaces("unsigned int", "unsignedint"));
        BOOST_TEST_NOT(
            isSameIgnoringOptionalSpaces("unsignedint", "unsigned int"));
        BOOST_TEST_NOT(isSameIgnoringOptionalSpaces("int", "int*"));
        BOOST_TEST_NOT(isSameIgnoringOptionalSpaces("int*", "int"));
        BOOST_TEST_NOT(isSameIgnoringOptionalSpaces("", "int"));
        BOOST_TEST_NOT(isSameIgnoringOptionalSpaces("int", "long"));
    }

    // A conversion operator is found by the type it converts to, one of
    // several words included: `S::operator long` reads the type as a
    // parameter list does.
    //
    // # Complexity
    //
    // The cost of one `build`, dominated by the Clang parse of the source.
    void
    testConversionOperator()
    {
        Fixture f;
        build(f,
            "namespace proj { struct S { operator long() const; }; }\n",
            "<tagfile>\n</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        BOOST_TEST(found(*f.corpus, "proj", "S::operator long") ==
            "corpus:proj::S::operator long");
    }

    // The scopes around a template are left out of a name that starts with
    // them, and of no other: `lib::X5` in `lib` is `X5`, and the `lib` of
    // `ext::lib::X5` is another scope.
    //
    // # Complexity
    //
    // O(1): a fixed number of short texts.
    void
    testRemoveScopeFromNames()
    {
        using detail::removeScopeFromNames;
        BOOST_TEST(removeScopeFromNames("lib::X5, int", "lib") == "X5, int");
        BOOST_TEST(removeScopeFromNames("a::b::x<a::y>*", "a::b") == "x<y>*");
        BOOST_TEST(removeScopeFromNames("ext::lib::X5", "lib") == "ext::lib::X5");
        BOOST_TEST(removeScopeFromNames("mylib::X5", "lib") == "mylib::X5");
        BOOST_TEST(removeScopeFromNames("library::X5", "lib") == "library::X5");
        BOOST_TEST(removeScopeFromNames("::lib::X5", "lib") == "::lib::X5");
        BOOST_TEST(removeScopeFromNames("lib::X5", "") == "lib::X5");
        BOOST_TEST(removeScopeFromNames("", "lib") == "");
    }

    // The scope around a scope is removed too, and the scope of another name
    // stays
    void
    testRemoveOuterScopeFromNames()
    {
        using detail::removeScopeFromNames;
        BOOST_TEST(removeScopeFromNames(
            "lib::node, lib::node*", "lib") == "node, node*");
        BOOST_TEST(removeScopeFromNames(
            "lib::detail::a, lib::b", "lib::detail") == "a, b");
    }

    // Both ends of a type lose their qualifiers, and a longer word stays
    void
    testRemoveConstVolatile()
    {
        using detail::removeConstVolatile;
        BOOST_TEST(
            removeConstVolatile("const lib::node volatile") == "lib::node");
        BOOST_TEST(removeConstVolatile("constant") == "constant");
        BOOST_TEST(removeConstVolatile("box<int const>") == "box<int const>");
        BOOST_TEST(removeConstVolatile("") == "");
    }

    // An entry is the page of the same declaration. The entry of the primary
    // template is also the page of a specialization that is only used
    void
    testEntryDocumentsSymbol()
    {
        auto const argumentsOf = [](std::string_view const reference)
        {
            auto const parsed = parse<detail::ParsedRef>(reference);
            BOOST_TEST(parsed.has_value());
            return parsed
                ? parsed->Components.back().TemplateArguments
                : std::vector<Polymorphic<TArg>>();
        };
        std::vector<Polymorphic<TArg>> const intArgument =
            argumentsOf("box<int>");
        std::vector<Polymorphic<TArg>> const charArgument =
            argumentsOf("box<char>");
        std::vector<Polymorphic<TArg>> const pointerArgument =
            argumentsOf("box<T*>");
        std::vector<Polymorphic<TParam>> const parameters = {
            Polymorphic<TParam>(std::in_place_type<TypeTParam>)};

        detail::TemplateSignature primary;
        primary.present = true;
        primary.params = parameters;
        detail::TemplateSignature partial = primary;
        partial.args = pointerArgument;
        partial.primary = true;
        detail::TemplateSignature explicitInt;
        explicitInt.present = true;
        explicitInt.args = intArgument;
        explicitInt.primary = true;
        detail::TemplateSignature explicitChar = explicitInt;
        explicitChar.args = charArgument;
        detail::TemplateSignature usedInt = explicitInt;
        usedInt.implicit = true;

        using detail::entryDocumentsSymbol;
        BOOST_TEST(entryDocumentsSymbol(primary, primary));
        BOOST_TEST_NOT(entryDocumentsSymbol(primary, explicitInt));
        BOOST_TEST_NOT(entryDocumentsSymbol(partial, primary));
        BOOST_TEST(entryDocumentsSymbol(partial, partial));
        BOOST_TEST_NOT(entryDocumentsSymbol(partial, explicitInt));
        BOOST_TEST(entryDocumentsSymbol(usedInt, primary));
        BOOST_TEST(entryDocumentsSymbol(usedInt, explicitInt));
        BOOST_TEST_NOT(entryDocumentsSymbol(usedInt, explicitChar));
    }

    // C++ has no using-declaration of a namespace, so a namespace that a
    // tagfile lists as `proj::lib::draw` is not the target of the
    // `using lib::draw;` in `proj`. A class is a target
    void
    testUsingDeclarationNamesNoNamespace()
    {
        Fixture f;
        buildWithLibrary(f,
            "namespace lib { void draw(); struct widget { void show(); }; }\n",
            "namespace proj {\n"
            "/// A function\nusing lib::draw;\n"
            "/// A class\nusing lib::widget;\n"
            "}\n",
            "<tagfile>\n" +
            compound("namespace", "proj", "proj.html",
                "    <namespace>proj::lib</namespace>\n") +
            compound("namespace", "proj::lib", "projlib.html",
                "    <namespace>proj::lib::draw</namespace>\n") +
            compound("namespace", "proj::lib::draw", "draw.html",
                member("function", "void", "now", "draw.html", "()")) +
            compound("struct", "lib::widget", "widget.html",
                member("function", "void", "show", "widget.html", "()")) +
            "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        BOOST_TEST(
            found(corpus, {}, "proj::lib::draw::now") ==
            "https://lib.example/draw.html");
        BOOST_TEST(found(corpus, {}, "proj::draw::now") == "");
        BOOST_TEST(
            found(corpus, {}, "proj::widget::show") ==
            "https://lib.example/widget.html");
    }

    // A specialization that the project declares has the page of the project,
    // when a tagfile lists only the primary template
    void
    testSpecializationOfTheProjectForTemplateOfTheLibrary()
    {
        Fixture f;
        buildWithLibrary(f,
            "namespace lib {\n"
            "template <class T> struct box { void get(); };\n"
            "}\n",
            "/// A class\nstruct mine {};\n"
            "/// A box\n"
            "template <> struct lib::box<mine> { void only(); };\n"
            "/// A box of a pointer\n"
            "template <class T> struct lib::box<T*> { void ptr(); };\n"
            "/// A function\n"
            "void f(lib::box<mine>, lib::box<int*>, lib::box<int>);\n"
            "/// A class\nstruct d1 : lib::box<mine> {};\n"
            "/// A class\nstruct d2 : lib::box<int> {};\n",
            "<tagfile>\n" +
            compound("struct", "lib::box", "box.html",
                "    <templarg>class T</templarg>\n" +
                member("function", "void", "get", "box.html", "()")) +
            "</tagfile>\n");
        MRDOCS_CHECK_OR(f.corpus);
        Corpus const& corpus = *f.corpus;
        std::string const page = "https://lib.example/box.html";
        // The text of a symbol has no template arguments, so the members tell
        // which specialization it is
        BOOST_TEST(linked(corpus, {}, "lib::box<mine>") == "corpus:lib::box");
        BOOST_TEST(
            linked(corpus, {}, "lib::box<mine>::only") ==
            "corpus:lib::box::only");
        BOOST_TEST(linked(corpus, {}, "lib::box<mine>::get") == "");
        BOOST_TEST(linked(corpus, {}, "lib::box<int*>") == "corpus:lib::box");
        BOOST_TEST(
            linked(corpus, {}, "lib::box<int*>::ptr") ==
            "corpus:lib::box::ptr");
        BOOST_TEST(linked(corpus, {}, "lib::box<int>") == page);
        BOOST_TEST(linked(corpus, {}, "lib::box") == page);
        BOOST_TEST(linked(corpus, {}, "lib::box<int>::get") == page);
        BOOST_TEST(linked(corpus, {}, "d1::only") == "corpus:lib::box::only");
        BOOST_TEST(linked(corpus, {}, "d1::get") == "");
        BOOST_TEST(linked(corpus, {}, "d2::get") == page);
        BOOST_TEST(linked(corpus, {}, "d2::only") == "");
    }

    // A lookup steps into a namespace, a record and an enum. An overload set
    // and a using-declaration hold IDs too, and no qualified name goes
    // through them.
    void
    testIsScope()
    {
        constexpr std::array<std::pair<SymbolKind, bool>, 14> kinds = {{
            {SymbolKind::None,           false},
            {SymbolKind::Namespace,      true},
            {SymbolKind::Record,         true},
            {SymbolKind::Function,       false},
            {SymbolKind::Overloads,      false},
            {SymbolKind::Enum,           true},
            {SymbolKind::EnumConstant,   false},
            {SymbolKind::Typedef,        false},
            {SymbolKind::Variable,       false},
            {SymbolKind::Guide,          false},
            {SymbolKind::NamespaceAlias, false},
            {SymbolKind::Using,          false},
            {SymbolKind::Concept,        false},
            {SymbolKind::Macro,          false},
        }};
        static_assert(
            kinds.size() ==
            static_cast<std::size_t>(countSymbolKind()) + 1);
        for (auto const& [kind, scope] : kinds)
        {
            BOOST_TEST(detail::isScope(kind) == scope);
        }
    }

    /*  Run the tests of the suite. */
    void
    run()
    {
        testIsScope();
        testRemoveOuterScopeFromNames();
        testRemoveConstVolatile();
        testEntryDocumentsSymbol();
        testUsingDeclarationNamesNoNamespace();
        testSpecializationOfTheProjectForTemplateOfTheLibrary();
        testCorpusMove();
        testDeeplyNestedClasses();
        testInlineNamespace();
        testMemberThroughAliasTemplateOfLibrary();
        testBestSpecializationInCorpus();
        testInlineNamespaceWithTagfileMembers();
        testNestedInlineNamespaceWithTagfileMembers();
        testTagfileEntriesUnderMovedInlineNamespace();
        testLookupGivesTheCorpusSymbol();
        testGetTemplate();
        testDefaultArgumentsAreGuessed();
        testAliasTemplateOfTagfile();
        testAliasTemplateOfReorderedParameters();
        testAliasTemplateCycles();
        testCorpusBaseOfTagfileClass();
        testCorpusAliasOfTagfileType();
        testNamespaceAliasAndUsingDeclaration();
        testLookupSearchesCorpusOnly();
        testTies();
        testRegularMembersFirst();
        testSpecializationThroughNames();
        testCycles();
        testPublicLookup();
        testPublicLookupWithoutTagfiles();
        testPublicLookupURLLessEntry();
        testSpecializationWithoutTagfileEntry();
        testLookupFromNonScopeContext();
        testDependencyKeepsItsEntry();
        testTagfileWalkStaysInTagfiles();
        testMemberHidesBaseMember();
        testGetTemplateWithTagfile();
        testBaseBacktracking();
        testArgumentsStayInTheCorpus();
        testContinuesInTagfileScope();
        testNameWithoutArgumentsIsTheTemplate();
        testBetterOverloadOfEitherSource();
        testMembersOfListedSpecialization();
        testArgumentOfTheProjectIsNoneOfTheLibrary();
        testListedSpecializationForClassOfTheProject();
        testArgumentsNameNoPlainFunction();
        testOverloadWithNamedLongParameter();
        testArgumentIsTheNearestListedClass();
        testMembersOfDeclaredSpecialization();
        testSameIgnoringOptionalSpaces();
        testRemoveScopeFromNames();
        testConversionOperator();
    }
};

TEST_SUITE(
    LookupTest,
    "clang.mrdocs.detail.Corpus.Lookup");

} // mrdocs
