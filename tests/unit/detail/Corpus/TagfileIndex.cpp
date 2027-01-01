//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/TagfileIndex/TagfileParser.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex/DeclarationText.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex/TagfileUrl.hpp>
#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include <mrdocs/detail/Corpus/Lookup.hpp>
#include <mrdocs/Config.hpp>
#include <mrdocs/Support/Filesystem/Temp.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <test_suite/test_suite.hpp>
#include <algorithm>
#include <ctime>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <unordered_map>
#include <variant>
#include <vector>

namespace mrdocs::detail::tagfile {

// Defined by the unit test of `StringPool`, the only file that defines
// `StringPoolTestAccess`
std::size_t
stringPoolByteSize(StringPool const& pool) noexcept;

// Defined by the unit test of `IndexedVector`, the only file that defines
// `IndexedVectorTestAccess`
std::size_t
tagfileEntriesCapacity(
    IndexedVector<EntryIndex, TagfileEntry> const& entries) noexcept;

/*  Compute the bytes and read the written texts of a `TagfileIndex` from its private members. */
struct TagfileIndexTestAccess
{
    /*  Return the number of bytes the tables of the index hold.

        The count is the capacity of `entries_` and `baseUrls_`, the bytes
        of `strings_`, the lists of `members_`, the positions of the written
        texts in `functionTexts_`, `templateParameterTexts_`,
        `specializationArgumentTexts_`, `baseTexts_` and `targetTexts_`. A
        node of a hash table counts as its value plus two pointers and a
        bucket as one pointer.
    */
    static std::size_t
    byteSize(TagfileIndex const& index) noexcept
    {
        std::size_t bytes =
            tagfileEntriesCapacity(index.entries_) * sizeof(TagfileEntry) +
            stringPoolByteSize(index.strings_) +
            index.baseUrls_.capacity() * sizeof(std::string);
        for (std::string const& baseUrl: index.baseUrls_)
        {
            bytes += baseUrl.capacity();
        }
        // The nodes of a hash table are approximated as the value and two
        // pointers, the link to the next node and the cached hash, plus one
        // pointer per bucket
        auto const hashed = []<class Map>(Map const& map)
        {
            return map.bucket_count() * sizeof(void*) +
                map.size() * (sizeof(typename Map::value_type) + 2 * sizeof(void*));
        };
        bytes += hashed(index.members_);
        for (auto const& [scope, list]: index.members_)
        {
            bytes += list.capacity() * sizeof(EntryIndex);
        }
        bytes += hashed(index.functionTexts_) +
            hashed(index.templateParameterTexts_) +
            hashed(index.specializationArgumentTexts_) +
            hashed(index.baseTexts_) +
            hashed(index.targetTexts_);
        for (auto const& [entry, texts]: index.templateParameterTexts_)
        {
            bytes += texts.capacity() * sizeof(StringIndex);
        }
        for (auto const& [record, texts]: index.baseTexts_)
        {
            bytes += texts.capacity() * sizeof(StringIndex);
        }
        return bytes;
    }

    /*  Return the `<base>` texts the index keeps for a record entry, empty for none. */
    static std::vector<std::string_view>
    baseTexts(TagfileIndex const& index, EntryIndex const record)
    {
        return texts(index, index.baseTexts_, record);
    }

    /*  Return the `<templarg>` texts the index keeps for an entry, empty for none. */
    static std::vector<std::string_view>
    templateParameterTexts(TagfileIndex const& index, EntryIndex const entry)
    {
        return texts(index, index.templateParameterTexts_, entry);
    }

    /*  Return the qualified name of an entry, `::` for the global namespace.

        A member of the global namespace starts with `::`, so `::middle`
        and `lib::middle` read apart.
    */
    static std::string
    nameOf(TagfileIndex const& index, EntryIndex const entry)
    {
        TagfileEntry const& e = index.entries_[entry];
        if (!e.parent)
        {
            return "::";
        }
        std::string const name(index.strings_.str(e.name));
        if (*e.parent == EntryIndex{})
        {
            return e.kind == SymbolKind::Namespace ? name : "::" + name;
        }
        return nameOf(index, *e.parent) + "::" + name;
    }

private:
    /*  Return the texts a map of the index keeps for an entry, empty for none. */
    static std::vector<std::string_view>
    texts(
        TagfileIndex const& index,
        std::unordered_map<EntryIndex, std::vector<StringIndex>> const& map,
        EntryIndex const entry)
    {
        std::vector<std::string_view> result;
        auto const it = map.find(entry);
        if (it != map.end())
        {
            for (StringIndex const text: it->second)
            {
                result.push_back(index.strings_.str(text));
            }
        }
        return result;
    }
};

} // mrdocs::detail::tagfile

namespace mrdocs {

using detail::tagfile::TagfileIndexTestAccess;

// Return the URL a reference leads to in the tagfiles, read from the global
// namespace as the lookup of `Lookup.hpp` reads it, with no corpus.
//
// # Example
// @code{.cpp}
// std::optional<std::string> const url =
//     tagfileUrl(index, "geom::polygon::area");
// assert(url == "https://geom.example/polygon.html#area");
// @endcode
//
// The index only lists names, so the tests that look at the URL of a name
// join the lookup and `TagfileIndex::url` here.
//
// # Complexity
// As `detail::resolveTagfileReference`, plus the length of the URL.
static
std::optional<std::string>
tagfileUrl(
    detail::tagfile::TagfileIndex const& index,
    std::string_view const reference)
{
    detail::LookupState<detail::tagfile::TagfileIndex::Node> state;
    detail::tagfile::TagfileIndex::Node const found =
        detail::resolveTagfileReference(index, state, index.global(), reference);
    return found ? index.url(*found) : std::nullopt;
}

// The processor time since `start`, in microseconds. Unlike the time on a
// wall clock, it does not grow when other programs load the machine.
static
long long
microsecondsSince(std::clock_t const start)
{
    return static_cast<long long>(std::clock() - start) * 1000000 /
        CLOCKS_PER_SEC;
}

// The lookup of a tagfile with no corpus: the algorithm of `Lookup.hpp`
// over the index alone, with the state it reads and writes.
//
// # Example
// @code{.cpp}
// TagfileLookup const lookup(index);
// Node const widget = lookup.resolveReference(
//     lookup.global(), "lib::widget");
// assert(lookup.kind(widget) == SymbolKind::Record);
// @endcode
//
// This class holds the state the algorithm reads and writes, and forwards
// the members the tests read, so that a test drives the same algorithm the
// library does instead of a lookup of its own.
//
// # Complexity
// Constant: it stores the reference to the index and the state.
class TagfileLookup
{
    detail::tagfile::TagfileIndex const& index_;

    // The state the lookup reads and writes: the aliases and records under
    // resolution, the depth of the expansion and the permissiveness of the
    // lookup. It is `mutable` because the members below are const.
    mutable detail::LookupState<detail::tagfile::TagfileIndex::Node> state_;

public:
    /// The node type of the tagfile source, the position of an entry
    using Node = detail::tagfile::TagfileIndex::Node;

    // A lookup over `index`.
    //
    // # Complexity
    // Constant: it stores the reference.
    explicit
    TagfileLookup(detail::tagfile::TagfileIndex const& index) noexcept
        : index_(index)
    {
    }

    // The global namespace of the index, the node every lookup starts at.
    Node
    global() const
    {
        return index_.global();
    }

    // The kind of symbol a node documents.
    SymbolKind
    kind(Node const node) const
    {
        return index_.kind(node);
    }

    // The node a reference names from the global namespace, as a tagfile
    // writes it: every component written with template arguments takes the
    // specialization the arguments select.
    //
    // # Complexity
    // O(L) to parse the reference of length L, plus the lookup of the
    // components and the picks of the specializations.
    Node
    resolveReference(Node const context, std::string_view const reference) const
    {
        return detail::resolveTagfileReference(index_, state_, context, reference);
    }

    // The node a written type names from a context, as a tagfile writes the
    // type of a base class: the `const` and `volatile` around it are
    // dropped.
    //
    // # Complexity
    // O(L) to parse the text of length L, plus the lookup of each component.
    Node
    resolveType(Node const context, std::string_view const text) const
    {
        return detail::resolveTagfileType(index_, state_, context, text);
    }

    // The entries the base classes of a record name, in written order,
    // without the names no tagfile lists.
    std::vector<Node>
    bases(Node const record) const
    {
        std::vector<Node> result;
        for (detail::NodeAndText<Node> const& base:
             detail::cachedBaseClasses(index_, state_, record))
        {
            if (base.node)
            {
                result.push_back(base.node);
            }
        }
        return result;
    }

    // The entry an alias names, or nothing.
    Node
    target(Node const alias) const
    {
        return detail::cachedAliasTarget(index_, state_, alias);
    }

    // The scope an entry is listed in, nothing for the global namespace.
    Node
    parent(Node const node) const
    {
        return index_.parent(node);
    }

    // The entries a lookup in `scope` finds under `name`, those of the
    // inline namespaces and unscoped enums of the scope included.
    std::vector<Node>
    members(Node const scope, std::string_view const name) const
    {
        detail::ParsedRefComponent component;
        component.Name = name;
        std::vector<Node> result;
        for (Node const member: index_.visibleMembers(scope, component))
        {
            result.push_back(member);
        }
        return result;
    }

    // What lookup reads of the function a node is.
    detail::FunctionSignature
    function(Node const node) const
    {
        return index_.function(node);
    }
};

// The fixture of the tests of `TagfileIndex`.
struct TagfileIndexTest
{
    // The base URL of the tagfiles of a test that writes no other.
    static
    constexpr std::string_view base_ = "https://example.org/ref/";

    // The node type the lookups return, the position of an entry of the
    // index, or nothing for a lookup that found nothing.
    //
    // # Example
    // @code{.cpp}
    // Symbols s;  // the fixture of testTagfileWrittenByMrdocs
    // Node const widget = s.find("lib::widget");
    // assert(widget.has_value());
    // assert(!Node{});
    // @endcode
    using Node = detail::tagfile::TagfileIndex::Node;

    // The index of the tagfiles a test has added, with the lookups a test
    // asks for: `insert` adds a tagfile to the index, and `url` gives the link
    // of a reference as the corpus resolves it.
    //
    // # Example
    // @code{.cpp}
    // Symbols s;
    // s.insert("<tagfile><compound kind=\"struct\"><name>lib::widget</name>"
    //     "<filename>widget.html</filename></compound></tagfile>");
    // assert(s.url("lib::widget") ==
    //     "https://example.org/ref/widget.html");
    // assert(s.url("lib::widget::missing") == "(not found)");
    // @endcode
    //
    // The tests resolve references through this one helper, so each reads
    // the URL of a name through the lookup of the library, instead of
    // making an index and a view by hand.
    struct Symbols
    {
        // The index every `insert` adds a tagfile to: after one `insert` of the
        // fixture of `testOverloadsByParameters`, for example, it lists
        // `lib::f`.
        //
        // The tagfiles go in the order of the `insert` calls, which is the
        // precedence order: a signature that two tagfiles list keeps the
        // one the first tagfile wrote. The index answers every lookup after
        // each `insert`, so a test can add a tagfile after it looked up names.
        detail::tagfile::TagfileIndex added;

        // Add the entries of `contents` under `base` to the index, and
        // check that it parses.
        void
        insert(std::string_view contents, std::string_view base = base_)
        {
            BOOST_TEST(added.insert(contents, base).has_value());
        }

        // The index of every added tagfile.
        detail::tagfile::TagfileIndex const&
        index() const
        {
            return added;
        }

        // A view of `index()` for the tests that resolve names and read the
        // tables directly.
        TagfileLookup
        view() const
        {
            return TagfileLookup(index());
        }

        // The entry a reference names from the global namespace, as in a
        // documentation comment.
        //
        // `lib::box<int>` takes the specialization.
        Node
        find(std::string_view reference) const
        {
            TagfileLookup const v = view();
            return v.resolveReference(v.global(), reference);
        }

        // The URL of the entry a reference names.
        //
        // It is "(not found)" when there is no such entry, and "(no URL)"
        // when the entry has no anchor file.
        std::string
        url(std::string_view reference) const
        {
            return urlOf(find(reference));
        }

        // The URL of the entry a node names, or "(not found)" for the null
        // node, or "(no URL)" when the entry has no anchor file.
        //
        // # Example
        // @code{.cpp}
        // Symbols s;  // the fixture of testOverloadsByParameters
        // Node const found = s.find("lib::f(int)");
        // assert(s.urlOf(found) == "https://example.org/ref/lib.html#fi");
        // assert(s.urlOf(Node{}) == "(not found)");
        // @endcode
        //
        // `url` forwards to it, so a test that already holds a node reads
        // its URL without resolving the reference a second time.
        //
        // # Complexity
        // Linear in the length of the anchor file and anchor of the entry,
        // as `TagfileIndex::url`.
        std::string
        urlOf(Node const found) const
        {
            if (!found)
            {
                return "(not found)";
            }
            std::optional<std::string> const url = index().url(*found);
            return url ? *url : "(no URL)";
        }

        // The kind of the symbol the entry a reference names documents, or
        // nothing when no entry matches.
        std::optional<SymbolKind>
        kindOf(std::string_view reference) const
        {
            Node const found = find(reference);
            return found ? std::optional(view().kind(found)) : std::nullopt;
        }
    };

    // The URL of an anchor in `lib.html`, the anchor file most test
    // tagfiles give their members.
    //
    // # Example
    // @code{.cpp}
    // assert(anchorUrl("fi") ==
    //     "https://example.org/ref/lib.html#fi");
    // @endcode
    //
    // A test with a tagfile that documents its members in `lib.html` compares
    // against it instead of repeating the address at every line. Without
    // it, each expected value would spell the base URL and the file.
    //
    // # Complexity
    // O(L) in the length L of the anchor to build the result.
    static
    std::string
    anchorUrl(std::string_view anchor)
    {
        std::string result(base_);
        result += "lib.html#";
        result += anchor;
        return result;
    }

    // The name of an overload set takes the URL of its first overload: the
    // tagfile documents `lib::f(int)` at `lib.html#fi`, `lib::f(double)` at
    // `lib.html#fd` and `lib::f()` at `lib.html#fn`, so each signature gets
    // `fi`, `fd` or `fn`, the name alone gets `fi`, and a parameter list no
    // overload has, `lib::f(int, int, int)`, also gets `fi`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testOverloadsByParameters()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>fi</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>fd</anchor>
    <arglist>(double x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>fn</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::f(int)") == anchorUrl("fi"));
        BOOST_TEST(s.url("lib::f(double)") == anchorUrl("fd"));
        BOOST_TEST(s.url("lib::f()") == anchorUrl("fn"));

        // The name alone is the overload set, which takes the URL of the
        // first overload
        BOOST_TEST(s.kindOf("lib::f") == SymbolKind::Function);
        BOOST_TEST(s.url("lib::f") == anchorUrl("fi"));

        // A parameter list no overload has gets the best partial match, as
        // a corpus lookup does
        BOOST_TEST(s.url("lib::f(int, int, int)") == anchorUrl("fi"));
    }

    // Qualifiers tell overloads apart as they do in a corpus: the members
    // `lib::widget::h()` and `h() const` get `#h0` and `#h1`, `r() &` and
    // `r() &&` get `#r0` and `#r1`, and `n() noexcept` gets `#n0`, while
    // `lookup` of `lib::widget::h() const` keeps the qualifier and also
    // gives `#h1`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testQualifiers()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::widget</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>int</type><name>h</name>
    <anchorfile>lib.html</anchorfile><anchor>h0</anchor>
    <arglist>()</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>h</name>
    <anchorfile>lib.html</anchorfile><anchor>h1</anchor>
    <arglist>() const</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>r</name>
    <anchorfile>lib.html</anchorfile><anchor>r0</anchor>
    <arglist>() &amp;</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>r</name>
    <anchorfile>lib.html</anchorfile><anchor>r1</anchor>
    <arglist>() &amp;&amp;</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>n</name>
    <anchorfile>lib.html</anchorfile><anchor>n0</anchor>
    <arglist>() noexcept</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::widget::h()") == anchorUrl("h0"));
        BOOST_TEST(s.url("lib::widget::h() const") == anchorUrl("h1"));
        BOOST_TEST(s.url("lib::widget::r() &") == anchorUrl("r0"));
        BOOST_TEST(s.url("lib::widget::r() &&") == anchorUrl("r1"));
        BOOST_TEST(s.url("lib::widget::n() noexcept") == anchorUrl("n0"));

        // The name of a symbol keeps the qualifier of a member function,
        // which the name of a type drops
        Node const constMember = s.view().resolveReference(
            s.view().global(), "lib::widget::h() const");
        BOOST_TEST(constMember);
        BOOST_TEST((constMember &&
            s.index().url(*constMember) == anchorUrl("h1")));
    }

    // What only a declaration says is not part of the signature: the
    // tagfile writes `virtual int area() const =0`, `scale(int, int)
    // override`, `scale(std::vector<int, A>, double) const final` and
    // `gone(const shape &) = delete`, and the test finds each one by
    // `lib::shape::area() const`, `lib::shape::scale(int, int)`,
    // `lib::shape::scale(std::vector<int, A>, double) const` and
    // `lib::shape::gone(shape const&)`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testDeclarationOnlyWordsAreStripped()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::shape</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>virtual int</type><name>area</name>
    <anchorfile>lib.html</anchorfile><anchor>a0</anchor>
    <arglist>() const =0</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>scale</name>
    <anchorfile>lib.html</anchorfile><anchor>s0</anchor>
    <arglist>(int x, int y=0) override</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>scale</name>
    <anchorfile>lib.html</anchorfile><anchor>s1</anchor>
    <arglist>(std::vector&lt; int, A &gt; v, double d = 1.5) const final</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>gone</name>
    <anchorfile>lib.html</anchorfile><anchor>g0</anchor>
    <arglist>(const shape &amp;) = delete</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::shape::area() const") == anchorUrl("a0"));
        BOOST_TEST(s.url("lib::shape::scale(int, int)") == anchorUrl("s0"));
        BOOST_TEST(s.url("lib::shape::scale(std::vector<int, A>, double) const") ==
            anchorUrl("s1"));
        BOOST_TEST(s.url("lib::shape::gone(shape const&)") == anchorUrl("g0"));
        BOOST_TEST(s.url("lib::shape::scale(int x, int y = 0)") ==
            anchorUrl("s0"));
    }

    // A specialization whose arguments the reference parser cannot read is
    // still one, so the name with `<>` and the bare name link to the
    // primary template.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testSpecializationWithUnreadArguments()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box&lt; N&lt; 3 &gt;</name>
  <filename>box3.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
</compound>
</tagfile>
)");
        std::string const expected = std::string(base_) + "box.html";
        BOOST_TEST(s.url("lib::box<>") == expected);
        BOOST_TEST(s.url("lib::box") == expected);
    }

    // Two tagfiles that write one function with and without its default
    // argument, or with `override`, give it two entries, and the earlier
    // one still answers.
    //
    // # Complexity
    //
    // O(n) to read and index the two fixtures of n characters; the
    // test then makes a fixed number of lookups.
    void
    testEarlierTagfileAnswersForOtherSpelling()
    {
        Symbols s;
        for (std::string_view const list: {"(int x=0)", "(int x) override"})
        {
            std::string const page = list.ends_with("override") ? "b" : "a";
            s.insert(
                "<tagfile><compound kind=\"namespace\"><name>lib</name>"
                "<filename>" + page + ".html</filename>"
                "<member kind=\"function\"><type>void</type><name>f</name>"
                "<anchorfile>" + page + ".html</anchorfile><anchor>f</anchor>"
                "<arglist>" + std::string(list) + "</arglist></member>"
                "</compound></tagfile>");
        }
        std::string const expected = std::string(base_) + "a.html#f";
        BOOST_TEST(s.url("lib::f(int)") == expected);
        BOOST_TEST(s.url("lib::f(int x = 1)") == expected);
        BOOST_TEST(s.url("lib::f") == expected);
    }

    // Template arguments in a compound's name tell specializations apart:
    // the tagfile documents `lib::box<T>` at `box.html`, `lib::box<int>` at
    // `box_int.html` and `lib::box<T*>` at `box_ptr.html`, so `lib::box`
    // gets `box.html` and `lib::box<int>` gets `box_int.html`; a member of
    // the primary, `lib::box::get()`, gets `box.html#gp` and a member of a
    // specialization, `lib::box<int>::get_int`, gets `box_int.html#gi`. A
    // member of the primary is not one of a specialization, so
    // `lib::box<int>::get` gets "(not found)".
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testClassTemplateSpecializations()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>T</type><name>get</name>
    <anchorfile>box.html</anchorfile><anchor>gp</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
  <member kind="function">
    <type>int</type><name>get_int</name>
    <anchorfile>box_int.html</anchorfile><anchor>gi</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; T * &gt;</name>
  <filename>box_ptr.html</filename>
  <templarg>class T</templarg>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::box") == base_.data() + std::string("box.html"));
        BOOST_TEST(s.url("lib::box<int>") ==
            base_.data() + std::string("box_int.html"));
        BOOST_TEST(s.url("lib::box<T*>") ==
            base_.data() + std::string("box_ptr.html"));
        BOOST_TEST(s.url("lib::box::get()") ==
            base_.data() + std::string("box.html#gp"));
        BOOST_TEST(s.url("lib::box<int>::get_int") ==
            base_.data() + std::string("box_int.html#gi"));

        // A member of the primary is not one of a specialization
        BOOST_TEST(s.url("lib::box<int>::get") == "(not found)");
    }

    // A reference resolves to the entry it names in a small tagfile, with no
    // corpus: from the namespace `lib`, `f(int)` and `f(double)` find the
    // two members, `lib::f(double)` finds the same entry as `f(double)`,
    // `box` finds the primary template and `box<int>` the explicit
    // specialization, and `missing` finds none.
    //
    // These references need no corpus: they run the algorithm of
    // `resolveReference` over the entries of a tagfile alone, which is the
    // half of a lookup that no corpus fills in, so a failure here is a
    // failure of the algorithm rather than of the metadata a corpus built.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testSmallTagfileLookup()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>fi</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>fd</anchor>
    <arglist>(double x)</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
</compound>
</tagfile>
)");
        TagfileLookup const lookup = s.view();
        Node const lib = s.find("lib");
        BOOST_TEST(lib);
        auto const found = [&](std::string_view const text)
        {
            return lookup.resolveReference(lib, text);
        };

        // The two members of `lib` that share the name `f` are told apart by
        // their parameters
        BOOST_TEST(s.urlOf(found("f(int)")) == anchorUrl("fi"));
        BOOST_TEST(s.urlOf(found("f(double)")) == anchorUrl("fd"));

        // A reference written with the scope it is looked up from finds the
        // same entry as the bare name
        BOOST_TEST(found("lib::f(double)") == found("f(double)"));

        // The bare name of a class template finds the primary, and the
        // arguments find the specialization they select
        BOOST_TEST(s.urlOf(found("box")) ==
            base_.data() + std::string("box.html"));
        BOOST_TEST(s.urlOf(found("box<int>")) ==
            base_.data() + std::string("box_int.html"));

        // A name no entry has does not resolve
        BOOST_TEST(!found("missing"));
    }

    // A member of an implicit instantiation takes the specialization the
    // arguments select, and the primary template when none matches: the
    // tagfile lists `lib::box<double>` with its own `inner`, so
    // `lib::box<double>::inner` gets `box_double_inner.html` and
    // `lib::box<long>::inner` gets the `inner` of the primary at
    // `box_inner.html`; the partial `lib::box<T*>` gives
    // `lib::box<int*>::inner` the file `box_ptr_inner.html`, and in a second
    // fixture a default argument makes `lib::pair<char>` the specialization
    // `lib::pair<char, int>` at `pair_char.html`, while
    // `lib::pair<char, long>` falls back to `pair.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testMemberOfInstantiationBySpecialization()
    {
        static constexpr std::string_view full = R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class kind="struct">lib::box::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>box_inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; double &gt;</name>
  <filename>box_double.html</filename>
  <class kind="struct">lib::box&lt; double &gt;::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box&lt; double &gt;::inner</name>
  <filename>box_double_inner.html</filename>
</compound>
</tagfile>
)";
        Symbols s;
        s.insert(full);
        auto const byArguments = [&](std::string_view text)
        {
            std::optional<std::string> const url =
                tagfileUrl(s.index(), text);
            return url ? *url : std::string("(not found)");
        };
        std::string const root(base_);
        BOOST_TEST(byArguments("lib::box<long>::inner") ==
            root + "box_inner.html");
        BOOST_TEST(byArguments("lib::box<double>::inner") ==
            root + "box_double_inner.html");
        BOOST_TEST(byArguments("lib::box::inner") == root + "box_inner.html");

        // A reference in a documentation comment takes the URL of the
        // primary template
        BOOST_TEST(byArguments("lib::box<long>") == root + "box.html");

        // An explicit specialization of another argument, with and without
        // the member
        Symbols withInner;
        withInner.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class kind="struct">lib::box::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>box_inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
  <class kind="struct">lib::box&lt; int &gt;::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;::inner</name>
  <filename>box_int_inner.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(tagfileUrl(withInner.index(), "lib::box<double>::inner") ==
            root + "box_inner.html");
        BOOST_TEST(tagfileUrl(withInner.index(), "lib::box<int>::inner") ==
            root + "box_int_inner.html");
        Symbols withoutInner;
        withoutInner.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class kind="struct">lib::box::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>box_inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(tagfileUrl(withoutInner.index(), "lib::box<double>::inner") ==
            root + "box_inner.html");
        BOOST_TEST(tagfileUrl(withoutInner.index(), "lib::box<int>::inner") ==
            std::nullopt);

        // A partial specialization is chosen by the arguments it matches
        Symbols partial;
        partial.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class kind="struct">lib::box::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>box_inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; T * &gt;</name>
  <filename>box_ptr.html</filename>
  <templarg>class T</templarg>
  <class kind="struct">lib::box&lt; T * &gt;::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box&lt; T * &gt;::inner</name>
  <filename>box_ptr_inner.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(tagfileUrl(partial.index(), "lib::box<int*>::inner") ==
            root + "box_ptr_inner.html");
        BOOST_TEST(tagfileUrl(partial.index(), "lib::box<int>::inner") ==
            root + "box_inner.html");

        // The same pick for a reference to the class and to its member
        BOOST_TEST(tagfileUrl(partial.index(), "lib::box<int*>") ==
            root + "box_ptr.html");
        BOOST_TEST(tagfileUrl(partial.index(), "lib::box<long>") ==
            root + "box.html");
        BOOST_TEST(tagfileUrl(partial.index(), "lib::box<long>::inner") ==
            root + "box_inner.html");

        // An argument left out takes the default of the primary template
        Symbols defaults;
        defaults.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::pair</name>
  <filename>pair.html</filename>
  <templarg>class T</templarg>
  <templarg>class U = int</templarg>
</compound>
<compound kind="struct">
  <name>lib::pair&lt; char, int &gt;</name>
  <filename>pair_char.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(tagfileUrl(defaults.index(), "lib::pair<char>") ==
            root + "pair_char.html");
        BOOST_TEST(tagfileUrl(defaults.index(), "lib::pair<char, long>") ==
            root + "pair.html");
    }

    // The function members of an implicit instantiation are found by their
    // name and parameters, and operators and conversions by their kind: the
    // tagfile lists `lib::tbox<T>` with `put`, two `get` overloads,
    // `operator==` and `operator bool`, so `lib::tbox<long>::put(int)` gets
    // `#tput`, `lib::tbox<long>::get(int)` gets `#tgi`,
    // `lib::tbox<long>::get(double)` gets `#tgd`,
    // `lib::tbox<long>::operator==(tbox const&) const` gets `#teq` and
    // `lib::tbox<long>::operator bool` gets `#tcb`; the explicit
    // `lib::tbox<char>` lists its own `get(int)` at `#tcg`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testFunctionMembersOfInstantiation()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::tbox</name>
  <filename>lib.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>put</name>
    <anchorfile>lib.html</anchorfile><anchor>tput</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>get</name>
    <anchorfile>lib.html</anchorfile><anchor>tgi</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>get</name>
    <anchorfile>lib.html</anchorfile><anchor>tgd</anchor>
    <arglist>(double x)</arglist>
  </member>
  <member kind="function">
    <type>bool</type><name>operator==</name>
    <anchorfile>lib.html</anchorfile><anchor>teq</anchor>
    <arglist>(const tbox &amp;rhs) const</arglist>
  </member>
  <member kind="function">
    <type></type><name>operator bool</name>
    <anchorfile>lib.html</anchorfile><anchor>tcb</anchor>
    <arglist>() const</arglist>
  </member>
  <class kind="struct">lib::tbox::nest</class>
</compound>
<compound kind="struct">
  <name>lib::tbox::nest</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>nf</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::tbox&lt; char &gt;</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>int</type><name>get</name>
    <anchorfile>lib.html</anchorfile><anchor>tcg</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
</tagfile>
)");
        auto const byArguments = [&](std::string_view text)
        {
            std::optional<std::string> const url =
                tagfileUrl(s.index(), text);
            return url ? *url : std::string("(not found)");
        };
        BOOST_TEST(byArguments("lib::tbox<long>::put(int)") == anchorUrl("tput"));
        BOOST_TEST(byArguments("lib::tbox<long>::put") == anchorUrl("tput"));
        BOOST_TEST(byArguments("lib::tbox<long>::get(int)") == anchorUrl("tgi"));
        BOOST_TEST(byArguments("lib::tbox<long>::get(double)") == anchorUrl("tgd"));
        BOOST_TEST(byArguments("lib::tbox<long>::operator==(tbox const&) const")
            == anchorUrl("teq"));
        BOOST_TEST(byArguments("lib::tbox<long>::operator bool") == anchorUrl("tcb"));
        BOOST_TEST(byArguments("lib::tbox<long>::nest::f(int)") == anchorUrl("nf"));
        BOOST_TEST(byArguments("lib::tbox<char>::get(int)") == anchorUrl("tcg"));
    }

    // A function template specialization is named with its arguments: the
    // tagfile lists the template `lib::g(T)` at `#gp` and `lib::g<int>(int)`
    // at `#gi`, so `lib::g<int>` gets `#gi` and `lib::g` gets `#gp`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testFunctionTemplateSpecialization()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>T</type><name>g</name>
    <anchorfile>lib.html</anchorfile><anchor>gp</anchor>
    <arglist>(T x)</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>g&lt; int &gt;</name>
    <anchorfile>lib.html</anchorfile><anchor>gi</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::g<int>") == anchorUrl("gi"));
        BOOST_TEST(s.url("lib::g") == anchorUrl("gp"));
    }

    // Members come to a class from its bases, unless it declares them: the
    // tagfile makes `lib::derived` derive from `lib::middle`, which derives
    // from `lib::base`, so `lib::derived::inherited` gets `base.html#bi`
    // through both levels, `lib::derived::own` gets its own
    // `derived.html#do` and not the `base.html#bo` of `lib::base::own`, and
    // `lib::derived::missing` gets "(not found)". The entry of
    // `lib::derived` is a `SymbolKind::Record` with one base class.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testBaseMembers()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>lib::middle</base>
  <member kind="function">
    <type>void</type><name>own</name>
    <anchorfile>derived.html</anchorfile><anchor>do</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::middle</name>
  <filename>middle.html</filename>
  <base>lib::base</base>
</compound>
<compound kind="class">
  <name>lib::base</name>
  <filename>base.html</filename>
  <member kind="function">
    <type>void</type><name>own</name>
    <anchorfile>base.html</anchorfile><anchor>bo</anchor>
    <arglist>()</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>inherited</name>
    <anchorfile>base.html</anchorfile><anchor>bi</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::derived::inherited") == root + "base.html#bi");
        BOOST_TEST(s.url("lib::middle::inherited") == root + "base.html#bi");
        BOOST_TEST(s.url("lib::derived::own") == root + "derived.html#do");
        BOOST_TEST(s.url("lib::base::own") == root + "base.html#bo");
        BOOST_TEST(s.url("lib::derived::missing") == "(not found)");

        Node const derived = s.find("lib::derived");
        BOOST_TEST((derived && s.view().kind(derived) == SymbolKind::Record));
        BOOST_TEST((derived && s.view().bases(derived).size() == 1));
    }

    // A typedef is a way into the members of the symbol it stands for: the
    // tagfile lists the typedef `lib::widget_td` with the type `widget`, so
    // `lib::widget_td` gets its own `lib.html#td` and
    // `lib::widget_td::nested` gets the member of `lib::widget` at
    // `nested.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testTypedefStep()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::widget</name>
  <filename>widget.html</filename>
  <class>lib::widget::nested</class>
</compound>
<compound kind="class">
  <name>lib::widget::nested</name>
  <filename>nested.html</filename>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>widget</type><name>widget_td</name>
    <anchorfile>lib.html</anchorfile><anchor>td</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::widget_td") == root + "lib.html#td");
        BOOST_TEST(s.url("lib::widget_td::nested") == root + "nested.html");
    }

    // A typedef of a typedef is a way into the members as well: the type of
    // `lib::first` is `widget` and the type of `lib::second` is `first`, so
    // `lib::second` gets its own `lib.html#second`, and both
    // `lib::first::nested` and `lib::second::nested` get `nested.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testTypedefChain()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::widget</name>
  <filename>widget.html</filename>
  <class>lib::widget::nested</class>
</compound>
<compound kind="class">
  <name>lib::widget::nested</name>
  <filename>nested.html</filename>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>widget</type><name>first</name>
    <anchorfile>lib.html</anchorfile><anchor>first</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>first</type><name>second</name>
    <anchorfile>lib.html</anchorfile><anchor>second</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::second") == root + "lib.html#second");
        BOOST_TEST(s.url("lib::first::nested") == root + "nested.html");
        BOOST_TEST(s.url("lib::second::nested") == root + "nested.html");
    }

    // A using-declaration is written as Doxygen writes it: a class becomes a
    // compound of the scope that declares it, with the anchor file of the
    // class, and a function a member of that scope with the anchor file of
    // the function. The tagfile copies `lib::other::plain` into `lib::other`
    // and into `lib`, so `lib::plain`, `lib::plain::f` and
    // `lib::other::plain::f` get `plain.html` and `plain.html#f`, and the
    // copy of `lib::other::g(int)` makes `lib::g(int)` and
    // `lib::other::g(int)` both get `other.html#g`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testUsingDeclarationsAsCopies()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::other::plain</name>
  <filename>plain.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>plain.html</anchorfile><anchor>f</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::plain</name>
  <filename>plain.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>plain.html</anchorfile><anchor>f</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::other</name>
  <filename>other.html</filename>
  <class kind="struct">lib::other::plain</class>
  <member kind="function">
    <type>void</type><name>g</name>
    <anchorfile>other.html</anchorfile><anchor>g</anchor>
    <arglist>(int)</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="struct">lib::plain</class>
  <member kind="function">
    <type>void</type><name>g</name>
    <anchorfile>other.html</anchorfile><anchor>g</anchor>
    <arglist>(int)</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::plain") == root + "plain.html");
        BOOST_TEST(s.url("lib::plain::f") == root + "plain.html#f");
        BOOST_TEST(s.url("lib::other::plain::f") == root + "plain.html#f");
        BOOST_TEST(s.url("lib::g(int)") == root + "other.html#g");
        BOOST_TEST(s.url("lib::other::g(int)") == root + "other.html#g");
    }

    // A typedef or a base that names a class template with arguments is the
    // primary template unless a specialization has those very arguments:
    // the typedef `dbox` names `box<double>`, which has no specialization,
    // so `lib::dbox::v` gets the `v` of the primary at `box.html#v` and
    // `lib::dbox::get_int` gets "(not found)"; `ibox` names `box<int>` and
    // `ii` derives from it, so both `lib::ibox::get_int` and
    // `lib::ii::get_int` get `box_int.html#gi`; the base of `dd` and the
    // typedef `lbox`, with an argument that is a parameter, stay with the primary.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testTemplateArgumentsOfTypedefsAndBases()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class>lib::box::inner</class>
  <member kind="variable">
    <type>T</type><name>v</name>
    <anchorfile>box.html</anchorfile><anchor>v</anchor>
    <arglist></arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
  <member kind="function">
    <type>int</type><name>get_int</name>
    <anchorfile>box_int.html</anchorfile><anchor>gi</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; T * &gt;</name>
  <filename>box_ptr.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::dd</name>
  <filename>dd.html</filename>
  <base>box&lt;double&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::ii</name>
  <filename>ii.html</filename>
  <base>box&lt;int&gt;</base>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>box&lt;double&gt;</type><name>dbox</name>
    <anchorfile>lib.html</anchorfile><anchor>dbox</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>box&lt;int&gt;</type><name>ibox</name>
    <anchorfile>lib.html</anchorfile><anchor>ibox</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>box&lt;T&gt;</type><name>lbox</name>
    <anchorfile>lib.html</anchorfile><anchor>lbox</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::dbox::v") == root + "box.html#v");
        BOOST_TEST(s.url("lib::dbox::inner") == root + "inner.html");
        BOOST_TEST(s.url("lib::dbox::get_int") == "(not found)");
        BOOST_TEST(s.url("lib::lbox::v") == root + "box.html#v");
        BOOST_TEST(s.url("lib::lbox::get_int") == "(not found)");
        BOOST_TEST(s.url("lib::dd::v") == root + "box.html#v");
        BOOST_TEST(s.url("lib::dd::get_int") == "(not found)");
        BOOST_TEST(s.url("lib::ibox::get_int") ==
            root + "box_int.html#gi");
        BOOST_TEST(s.url("lib::ii::get_int") == root + "box_int.html#gi");
    }

    // The arguments of a typedef or a base are matched with the ones of the
    // specializations once the default arguments are filled in, so the
    // arguments written and the ones a specialization has can differ in
    // whether they spell a default: `lib::ser<T, Enable = void>` makes the
    // typedef `lib::sintv` and the base `lib::dsintv`, both `ser<int,
    // void>`, get `from_int` from `ser_int.html#fi`; `lib::fint` and
    // `lib::dfint` get `fi` from `fmtr_int.html#fi`; `lib::dother`, a base
    // `fmtr<int, long>`, gets "(not found)"; and `lib::sdbl`, a typedef of
    // `ser<double>`, gets `generic` from `ser.html#g`.
    //
    // A default that names an earlier parameter stands for its argument:
    // `lib::pi` is `pr<int, int>`, which `pr<T, T>` matches, so
    // `lib::pi::same` and `lib::dpi::same` get `pr_same.html#s`, while
    // `lib::pl`, `pr<int, long>`, gets `pr.html#g` and no `same`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testDefaultTemplateArguments()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::ser</name>
  <filename>ser.html</filename>
  <templarg>class T</templarg>
  <templarg>class Enable = void</templarg>
  <member kind="function">
    <type>void</type><name>generic</name>
    <anchorfile>ser.html</anchorfile><anchor>g</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::ser&lt; int &gt;</name>
  <filename>ser_int.html</filename>
  <member kind="function">
    <type>void</type><name>from_int</name>
    <anchorfile>ser_int.html</anchorfile><anchor>fi</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::fmtr</name>
  <filename>fmtr.html</filename>
  <templarg>class T</templarg>
  <templarg>class C = char</templarg>
</compound>
<compound kind="struct">
  <name>lib::fmtr&lt; int, char &gt;</name>
  <filename>fmtr_int.html</filename>
  <member kind="function">
    <type>void</type><name>fi</name>
    <anchorfile>fmtr_int.html</anchorfile><anchor>fi</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dsintv</name>
  <filename>dsintv.html</filename>
  <base>ser&lt;int, void&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dfint</name>
  <filename>dfint.html</filename>
  <base>fmtr&lt;int&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dother</name>
  <filename>dother.html</filename>
  <base>fmtr&lt;int, long&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::pr</name>
  <filename>pr.html</filename>
  <templarg>class T</templarg>
  <templarg>class U = T</templarg>
  <member kind="function">
    <type>void</type><name>g</name>
    <anchorfile>pr.html</anchorfile><anchor>g</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::pr&lt; T, T &gt;</name>
  <filename>pr_same.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>same</name>
    <anchorfile>pr_same.html</anchorfile><anchor>s</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dpi</name>
  <filename>dpi.html</filename>
  <base>pr&lt;int&gt;</base>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>pr&lt;int&gt;</type><name>pi</name>
    <anchorfile>lib.html</anchorfile><anchor>pi</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>pr&lt;int, long&gt;</type><name>pl</name>
    <anchorfile>lib.html</anchorfile><anchor>pl</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>ser&lt;int, void&gt;</type><name>sintv</name>
    <anchorfile>lib.html</anchorfile><anchor>sintv</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>fmtr&lt;int&gt;</type><name>fint</name>
    <anchorfile>lib.html</anchorfile><anchor>fint</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>ser&lt;double&gt;</type><name>sdbl</name>
    <anchorfile>lib.html</anchorfile><anchor>sdbl</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::sintv::from_int") == root + "ser_int.html#fi");
        BOOST_TEST(s.url("lib::sintv::generic") == "(not found)");
        BOOST_TEST(s.url("lib::dsintv::from_int") == root + "ser_int.html#fi");
        BOOST_TEST(s.url("lib::fint::fi") == root + "fmtr_int.html#fi");
        BOOST_TEST(s.url("lib::dfint::fi") == root + "fmtr_int.html#fi");
        BOOST_TEST(s.url("lib::dother::fi") == "(not found)");
        BOOST_TEST(s.url("lib::sdbl::generic") == root + "ser.html#g");
        BOOST_TEST(s.url("lib::sdbl::from_int") == "(not found)");

        // A default that names an earlier parameter stands for its argument:
        // pr<int> is pr<int, int>, which pr<T, T> matches, and pr<int, long>
        // is the primary
        BOOST_TEST(s.url("lib::pi::same") == root + "pr_same.html#s");
        BOOST_TEST(s.url("lib::dpi::same") == root + "pr_same.html#s");
        BOOST_TEST(s.url("lib::pi::g") == "(not found)");
        BOOST_TEST(s.url("lib::pl::g") == root + "pr.html#g");
        BOOST_TEST(s.url("lib::pl::same") == "(not found)");
    }

    // A default argument that names the parameters before it, in any way,
    // stands for the arguments given to them, so a partial specialization
    // that calls its own parameter `T` is not confused with the `T` of the
    // primary template: `lib::hs<T, H = hash<T>>` makes the base `dhs`,
    // `hs<int*>`, get `hptr` from `hs_ptr.html#hptr`, and the base `dhsi`,
    // `hs<int>`, get `prim` from `hs.html#prim`; `lib::st<T, Cmp =
    // less<T>>` makes `dst`, `st<int, less<int>>`, get `si` from
    // `st_int.html#si`, and `dstl`, `st<int, less<long>>`, get `prim` from
    // `st.html#prim`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testDefaultsNamingParameters()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::hash</name>
  <filename>hash.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::hs</name>
  <filename>hs.html</filename>
  <templarg>class T</templarg>
  <templarg>class H = hash&lt;T&gt;</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>hs.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::hs&lt; T * &gt;</name>
  <filename>hs_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>hptr</name>
    <anchorfile>hs_ptr.html</anchorfile><anchor>hptr</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dhs</name>
  <filename>dhs.html</filename>
  <base>hs&lt;int *&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dhsi</name>
  <filename>dhsi.html</filename>
  <base>hs&lt;int&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dhsh</name>
  <filename>dhsh.html</filename>
  <base>hs&lt;int *, hash&lt;int *&gt;&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::less</name>
  <filename>less.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::st</name>
  <filename>st.html</filename>
  <templarg>class T</templarg>
  <templarg>class Cmp = less&lt;T&gt;</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>st.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::st&lt; int &gt;</name>
  <filename>st_int.html</filename>
  <member kind="function">
    <type>void</type><name>si</name>
    <anchorfile>st_int.html</anchorfile><anchor>si</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dst</name>
  <filename>dst.html</filename>
  <base>st&lt;int, less&lt;int&gt;&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dstl</name>
  <filename>dstl.html</filename>
  <base>st&lt;int, less&lt;long&gt;&gt;</base>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::dhs::hptr") == root + "hs_ptr.html#hptr");
        BOOST_TEST(s.url("lib::dhs::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dhsh::hptr") == root + "hs_ptr.html#hptr");
        BOOST_TEST(s.url("lib::dhsi::prim") == root + "hs.html#prim");
        BOOST_TEST(s.url("lib::dhsi::hptr") == "(not found)");
        BOOST_TEST(s.url("lib::dst::si") == root + "st_int.html#si");
        BOOST_TEST(s.url("lib::dstl::prim") == root + "st.html#prim");
        BOOST_TEST(s.url("lib::dstl::si") == "(not found)");
    }

    // A specialization that a constraint selects is never chosen: the
    // tagfile writes the constrained partial `lib::cq<T>`, so `lib::dcq`,
    // with the base `cq<double>`, gets neither `prim` nor `small`, while
    // the partial `lib::fm<T>`, with arguments that are not the primary's
    // parameters, is chosen and gives `lib::dfd` and `lib::dfi` `integral`
    // from `fm_int.html#integral`. The base `cq2<int*>`, with a partial that is
    // more than its parameters, gets `ptr` from `cq2_ptr.html#ptr`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testConstrainedSpecializations()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::fm</name>
  <filename>fm.html</filename>
  <templarg>class T</templarg>
  <templarg>class E = void</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>fm.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::fm&lt; T &gt;</name>
  <filename>fm_int.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>integral</name>
    <anchorfile>fm_int.html</anchorfile><anchor>integral</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dfd</name>
  <filename>dfd.html</filename>
  <base>fm&lt;double&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dfi</name>
  <filename>dfi.html</filename>
  <base>fm&lt;int&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::cq</name>
  <filename>cq.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>cq.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::cq&lt; T &gt;</name>
  <filename>cq_small.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>small</name>
    <anchorfile>cq_small.html</anchorfile><anchor>small</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dcq</name>
  <filename>dcq.html</filename>
  <base>cq&lt;double&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::cq2</name>
  <filename>cq2.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::cq2&lt; T * &gt;</name>
  <filename>cq2_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>ptr</name>
    <anchorfile>cq2_ptr.html</anchorfile><anchor>ptr</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dcq2</name>
  <filename>dcq2.html</filename>
  <base>cq2&lt;int *&gt;</base>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::dfd::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dfi::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dcq::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dcq::small") == "(not found)");

        // A partial specialization with the arguments of the primary
        // template stands for every argument when its constraint is not
        // written
        BOOST_TEST(s.url("lib::dfd::integral") ==
            root + "fm_int.html#integral");
        BOOST_TEST(s.url("lib::dfi::integral") ==
            root + "fm_int.html#integral");

        // A partial specialization that is more than its parameters is
        // still chosen
        BOOST_TEST(s.url("lib::dcq2::ptr") == root + "cq2_ptr.html#ptr");
    }

    // A parameter declared with a type-constraint, as in `std::integral T`,
    // may reject the arguments the pattern fits, so the partial
    // specialization is not picked. A constant parameter of a fundamental
    // or library type is no constraint. The test resolves five references:
    // `lib::k5<double*>` and `lib::k9<char, 4>` get "(not found)",
    // `lib::k7<double*>`, with the parameter `typename T`, gets
    // `k7_ptr.html`, `lib::k8<char*, 3>` gets `k8_ptr.html`, and
    // `lib::k9<char, 3>` gets `k9_three.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testTypeConstrainedParameters()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::k5</name>
  <filename>k5.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::k5&lt; T * &gt;</name>
  <filename>k5_ptr.html</filename>
  <templarg>std::integral T</templarg>
</compound>
<compound kind="struct">
  <name>lib::k7</name>
  <filename>k7.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::k7&lt; T * &gt;</name>
  <filename>k7_ptr.html</filename>
  <templarg>typename T</templarg>
</compound>
<compound kind="struct">
  <name>lib::k8</name>
  <filename>k8.html</filename>
  <templarg>class T</templarg>
  <templarg>std::size_t N</templarg>
</compound>
<compound kind="struct">
  <name>lib::k8&lt; T *, N &gt;</name>
  <filename>k8_ptr.html</filename>
  <templarg>class T</templarg>
  <templarg>std::size_t N</templarg>
</compound>
<compound kind="struct">
  <name>lib::k9</name>
  <filename>k9.html</filename>
  <templarg>class T</templarg>
  <templarg>std::integral auto N</templarg>
</compound>
<compound kind="struct">
  <name>lib::k9&lt; T, 3 &gt;</name>
  <filename>k9_three.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::k9&lt; T, 4 &gt;</name>
  <filename>k9_four.html</filename>
  <templarg>class T</templarg>
  <templarg>std::integral auto N</templarg>
</compound>
</tagfile>
)");
        std::string const root(base_);
        // The constraint of the partial specialization may reject double*,
        // so the name links to neither it nor the primary template
        BOOST_TEST(!tagfileUrl(s.index(), "lib::k5<double*>"));
        // A parameter declared with typename is not constrained
        BOOST_TEST(tagfileUrl(s.index(), "lib::k7<double*>") ==
            root + "k7_ptr.html");
        // A constant parameter of a library type is not constrained
        BOOST_TEST(tagfileUrl(s.index(), "lib::k8<char*, 3>") ==
            root + "k8_ptr.html");
        // A constrained placeholder makes its specialization uncertain only
        BOOST_TEST(!tagfileUrl(s.index(), "lib::k9<char, 4>"));
        BOOST_TEST(tagfileUrl(s.index(), "lib::k9<char, 3>") ==
            root + "k9_three.html");
    }

    // The type of a non-type parameter is told from a type-constraint by
    // what the tagfiles list: a concept constrains the specialization, a
    // class, an enumeration or an alias does not, and so do the fundamental
    // and integer types. A name nothing lists is uncertain, so constrained.
    // The test builds one pair of `lib::cN<T*, V>` specializations per
    // parameter and resolves `lib::cN<int*, arg>`: the parameters of type `order`, `index_t`,
    // `uintptr_t`, `intmax_t`, `std::size_t`, `int`, `bool`, `auto` and for
    // a declaration with a template parameter as its type (`T V`, `T * V`,
    // `typename T::type V`, `T::type V`) give the `_ptr` file, while the
    // parameters of type `lib::integral_like`, `integral_like`, `std::integral`,
    // `std::same_as<int>` and `mystery`, a name nothing lists, find no
    // entry. A default that names its own parameter, a pack and a
    // template template parameter work as they do in a corpus:
    // `lib::dd<int*, char>` gets `dd_ptr.html` and `lib::tt<lib::alloc<int>>`
    // gets `tt_tmpl.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the one fixture of n characters,
    // which holds the c cases; the test then makes one lookup per case.
    void
    testNonTypeParameterTypes()
    {
        struct Case
        {
            std::string declaration;
            std::string argument;
            bool picked;
        };
        std::vector<Case> const cases = {
            {"order V", "lib::order::big", true},
            {"index_t V", "3", true},
            {"uintptr_t V", "4", true},
            {"intmax_t V", "4", true},
            {"std::size_t V", "4", true},
            {"int V", "4", true},
            {"bool V", "true", true},
            {"T * V", "0", true},
            {"T V", "0", true},
            {"auto V", "4", true},
            {"typename T::type V", "4", true},
            {"T::type V", "4", true},
            {"lib::integral_like V", "4", false},
            {"integral_like V", "4", false},
            {"std::integral V", "4", false},
            {"std::same_as&lt; int &gt; V", "4", false},
            {"mystery V", "4", false}};
        std::string xml = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="enumeration">
    <type></type><name>order</name>
    <anchorfile>lib.html</anchorfile><anchor>e1</anchor><arglist></arglist>
  </member>
  <member kind="typedef">
    <type>int</type><name>index_t</name>
    <anchorfile>lib.html</anchorfile><anchor>t1</anchor><arglist></arglist>
  </member>
</compound>
<compound kind="concept">
  <name>lib::integral_like</name>
  <filename>integral_like.html</filename>
  <templarg>class T</templarg>
</compound>
)";
        for (std::size_t i = 0; i < cases.size(); ++i)
        {
            std::string const n = "c" + std::to_string(i);
            xml += "<compound kind=\"struct\"><name>lib::" + n +
                "</name><filename>" + n + ".html</filename>"
                "<templarg>class T</templarg><templarg>" +
                cases[i].declaration + "</templarg></compound>\n";
            xml += "<compound kind=\"struct\"><name>lib::" + n +
                "&lt; T *, V &gt;</name><filename>" + n + "_ptr.html"
                "</filename><templarg>class T</templarg><templarg>" +
                cases[i].declaration + "</templarg></compound>\n";
        }
        xml += R"(<compound kind="struct">
  <name>lib::dd</name><filename>dd.html</filename>
  <templarg>class T = std::allocator&lt; T &gt;</templarg>
  <templarg>typename... Args</templarg>
</compound>
<compound kind="struct">
  <name>lib::dd&lt; T *, Args... &gt;</name><filename>dd_ptr.html</filename>
  <templarg>class T = std::allocator&lt; T &gt;</templarg>
  <templarg>typename... Args</templarg>
</compound>
<compound kind="struct">
  <name>lib::arr</name><filename>arr.html</filename>
  <templarg>class T</templarg><templarg>std::size_t N</templarg>
</compound>
<compound kind="struct">
  <name>lib::arr&lt; T *, N &gt;</name><filename>arr_ptr.html</filename>
  <templarg>class T</templarg><templarg>std::size_t N</templarg>
</compound>
<compound kind="struct">
  <name>lib::tsize</name><filename>tsize.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::tsize&lt; arr&lt; T, N &gt; &gt;</name>
  <filename>tsize_arr.html</filename>
  <templarg>class T</templarg><templarg>std::size_t N</templarg>
</compound>
<compound kind="struct">
  <name>lib::tt</name><filename>tt.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::tt&lt; TT&lt; T &gt; &gt;</name><filename>tt_tmpl.html</filename>
  <templarg>template&lt; class &gt; class TT</templarg>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::alloc</name><filename>alloc.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::other</name><filename>other.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::same</name><filename>same.html</filename>
  <templarg>int A</templarg><templarg>int B</templarg>
</compound>
<compound kind="struct">
  <name>lib::same&lt; N, N &gt;</name><filename>same_eq.html</filename>
  <templarg>int N</templarg>
</compound>
<compound kind="struct">
  <name>lib::pr</name><filename>pr.html</filename>
  <templarg>class T</templarg><templarg>class U</templarg>
</compound>
<compound kind="struct">
  <name>lib::pr&lt; TT&lt; T &gt;, TT&lt; T &gt; &gt;</name>
  <filename>pr_both.html</filename>
  <templarg>template&lt; class &gt; class TT</templarg>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::is_spec</name><filename>is_spec.html</filename>
  <templarg>class T</templarg>
  <templarg>template&lt; class &gt; class C</templarg>
</compound>
<compound kind="struct">
  <name>lib::is_spec&lt; C&lt; T &gt;, C &gt;</name>
  <filename>is_spec_yes.html</filename>
  <templarg>template&lt; class &gt; class C</templarg>
  <templarg>class T</templarg>
</compound>
</tagfile>
)";
        Symbols s;
        s.insert(xml);
        std::string const root(base_);
        for (std::size_t i = 0; i < cases.size(); ++i)
        {
            std::string const n = "c" + std::to_string(i);
            std::optional<std::string> const found = tagfileUrl(s.index(),
                "lib::" + n + "<int*, " + cases[i].argument + ">");
            if (cases[i].picked)
            {
                BOOST_TEST(found == root + n + "_ptr.html");
            }
            else
            {
                BOOST_TEST(!found);
            }
        }
        // The other parameters of the round: a default that names its own
        // parameter, a pack, a constant of a library type, a template
        // template parameter, and the parameters of a pattern
        BOOST_TEST(tagfileUrl(s.index(), "lib::dd<int*, char>") ==
            root + "dd_ptr.html");
        BOOST_TEST(tagfileUrl(s.index(), "lib::arr<int*, 3>") ==
            root + "arr_ptr.html");
        BOOST_TEST(tagfileUrl(s.index(), "lib::tsize<lib::arr<int, 3>>") ==
            root + "tsize_arr.html");
        BOOST_TEST(tagfileUrl(s.index(), "lib::tt<lib::alloc<int>>") ==
            root + "tt_tmpl.html");
        BOOST_TEST(tagfileUrl(s.index(), "lib::tt<int>") == root + "tt.html");
        // A bare template template parameter stands for the template
        // written, as it does when it is written with arguments
        BOOST_TEST(tagfileUrl(s.index(),
            "lib::is_spec<lib::alloc<int>, lib::alloc>") ==
            root + "is_spec_yes.html");
        BOOST_TEST(tagfileUrl(s.index(),
            "lib::is_spec<lib::alloc<int>, lib::other>") ==
            root + "is_spec.html");
        // Arguments that do not match keep the primary template, and a
        // parameter that occurs twice has to match the same argument
        BOOST_TEST(tagfileUrl(s.index(), "lib::arr<int, 3>") ==
            root + "arr.html");
        BOOST_TEST(tagfileUrl(s.index(), "lib::tsize<int>") ==
            root + "tsize.html");
        BOOST_TEST(tagfileUrl(s.index(), "lib::same<3, 4>") ==
            root + "same.html");
        BOOST_TEST(tagfileUrl(s.index(), "lib::same<3, 3>") ==
            root + "same_eq.html");
        BOOST_TEST(tagfileUrl(s.index(),
            "lib::pr<lib::alloc<int>, lib::other<int>>") ==
            root + "pr.html");
        BOOST_TEST(tagfileUrl(s.index(),
            "lib::pr<lib::alloc<int>, lib::alloc<int>>") ==
            root + "pr_both.html");
    }

    // A constrained partial specialization only stands in the way of a base
    // when no unconstrained one that matches is more specialized, as C++
    // ranks them by their arguments first: the base `lib::cz<int*>` gets
    // `ptr` from `cz_ptr.html#ptr` and neither `small` nor `prim`, because
    // `cz<T*>` is more specialized than the constrained `cz<T>`; the base
    // `lib::cz<int>` gets neither either; and the base `lib::fe<int*>`
    // gets `ptr` from `fe_ptr.html#ptr`, while `lib::fe<double>`, which
    // only the partial with the argument `enable_if_t<is_int<T>::value>`
    // could match, gets neither `prim` nor `integral`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testConstrainedAndMoreSpecialized()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::cz</name>
  <filename>cz.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>cz.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::cz&lt; T &gt;</name>
  <filename>cz_small.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>small</name>
    <anchorfile>cz_small.html</anchorfile><anchor>small</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::cz&lt; T * &gt;</name>
  <filename>cz_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>ptr</name>
    <anchorfile>cz_ptr.html</anchorfile><anchor>ptr</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dcz</name>
  <filename>dcz.html</filename>
  <base>cz&lt;int *&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dcz1</name>
  <filename>dcz1.html</filename>
  <base>cz&lt;int&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::fe</name>
  <filename>fe.html</filename>
  <templarg>class T</templarg>
  <templarg>class E = void</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>fe.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::fe&lt; T, enable_if_t&lt; is_int&lt; T &gt;::value &gt; &gt;</name>
  <filename>fe_int.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>integral</name>
    <anchorfile>fe_int.html</anchorfile><anchor>integral</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::fe&lt; T * &gt;</name>
  <filename>fe_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>ptr</name>
    <anchorfile>fe_ptr.html</anchorfile><anchor>ptr</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dfp</name>
  <filename>dfp.html</filename>
  <base>fe&lt;int *&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dfd</name>
  <filename>dfd.html</filename>
  <base>fe&lt;double&gt;</base>
</compound>
</tagfile>
)");
        std::string const root(base_);

        // cz<T*> is more specialized than the constrained cz<T>
        BOOST_TEST(s.url("lib::dcz::ptr") == root + "cz_ptr.html#ptr");
        BOOST_TEST(s.url("lib::dcz::small") == "(not found)");
        BOOST_TEST(s.url("lib::dcz::prim") == "(not found)");

        // Only the constrained one matches an int
        BOOST_TEST(s.url("lib::dcz1::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dcz1::small") == "(not found)");

        // The same with a partial specialization with an argument hiding its
        // parameter
        BOOST_TEST(s.url("lib::dfp::ptr") == root + "fe_ptr.html#ptr");
        BOOST_TEST(s.url("lib::dfp::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dfd::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dfd::integral") == "(not found)");
    }

    // A partial specialization with an argument that uses its parameter
    // where it cannot be deduced, such as a detection trait, may apply to
    // any written argument, so a base gets no link when it could match: the
    // base `has_x<WX>` of `lib::dhx` gets neither `yes`
    // (`has_x_yes.html`) nor `no` (`has_x.html`). A class template in the
    // argument, such as `vec<T>`, is deduced from, so `lib::dtv`, where the base
    // is `tv<vec<int>>`, gets `v` from `tv_vec.html#v`, and `lib::dtv2`,
    // where the base is `tv<int>`, gets `prim` from `tv.html#prim`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testNonDeducedArguments()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::has_x</name>
  <filename>has_x.html</filename>
  <templarg>class T</templarg>
  <templarg>class E = void</templarg>
  <member kind="function">
    <type>void</type><name>no</name>
    <anchorfile>has_x.html</anchorfile><anchor>no</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::has_x&lt; T, void_t&lt; typename T::x &gt; &gt;</name>
  <filename>has_x_yes.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>yes</name>
    <anchorfile>has_x_yes.html</anchorfile><anchor>yes</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dhx</name>
  <filename>dhx.html</filename>
  <base>has_x&lt;WX&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::vec</name>
  <filename>vec.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::tv</name>
  <filename>tv.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>tv.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::tv&lt; vec&lt; T &gt; &gt;</name>
  <filename>tv_vec.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>v</name>
    <anchorfile>tv_vec.html</anchorfile><anchor>v</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dtv</name>
  <filename>dtv.html</filename>
  <base>tv&lt;vec&lt;int&gt;&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dtv2</name>
  <filename>dtv2.html</filename>
  <base>tv&lt;int&gt;</base>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::dhx::yes") == "(not found)");
        BOOST_TEST(s.url("lib::dhx::no") == "(not found)");

        // A class template in the argument, such as vec<T>, is deduced
        // from: tv<vec<int>> reaches tv<vec<T>> and tv<int> reaches the primary
        BOOST_TEST(s.url("lib::dtv::v") == root + "tv_vec.html#v");
        BOOST_TEST(s.url("lib::dtv::prim") == "(not found)");
        BOOST_TEST(s.url("lib::dtv2::prim") == root + "tv.html#prim");
    }

    // Qualifiers on a class type that one side names with its namespace
    // and the other without are the same type: the base
    // `dmi<const lib::Node *>` of `lib::ub` and the base `dmi<const Node *>`
    // of `lib::ub2` both get `cn` from `dmi_cn.html#cn`, the base
    // `dmi<volatile lib::Node>` of `lib::ubv` gets `vn` from
    // `dmi_vn.html#vn`, and the primary `prim` is found through none of
    // them.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testQualifiedClassArguments()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::Node</name>
  <filename>node.html</filename>
</compound>
<compound kind="struct">
  <name>lib::dmi</name>
  <filename>dmi.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>dmi.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dmi&lt; const Node * &gt;</name>
  <filename>dmi_cn.html</filename>
  <member kind="function">
    <type>void</type><name>cn</name>
    <anchorfile>dmi_cn.html</anchorfile><anchor>cn</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dmi&lt; volatile Node &gt;</name>
  <filename>dmi_vn.html</filename>
  <member kind="function">
    <type>void</type><name>vn</name>
    <anchorfile>dmi_vn.html</anchorfile><anchor>vn</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::ub</name>
  <filename>ub.html</filename>
  <base>dmi&lt;const lib::Node *&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::ub2</name>
  <filename>ub2.html</filename>
  <base>dmi&lt;const Node *&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::ubv</name>
  <filename>ubv.html</filename>
  <base>dmi&lt;volatile lib::Node&gt;</base>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::ub::cn") == root + "dmi_cn.html#cn");
        BOOST_TEST(s.url("lib::ub2::cn") == root + "dmi_cn.html#cn");
        BOOST_TEST(s.url("lib::ub::prim") == "(not found)");
        BOOST_TEST(s.url("lib::ubv::vn") == root + "dmi_vn.html#vn");
        BOOST_TEST(s.url("lib::ubv::prim") == "(not found)");
    }

    // A base written outside the namespace of the library, with library
    // types spelled with that namespace, names the specializations the
    // library declares for them: the base `lib::s<lib::N>` of `user::u1`
    // gets `a` from `s_n.html#a`, the base `lib::s<const lib::N *>` of
    // `user::u4` gets `d` from `s_cn.html#d`, the base
    // `lib::s<lib::wrapper<int>>` of `user::u5` gets `w` from `s_w.html#w`,
    // and the same base on the global `g1` gets `a` too.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testSpecializationsNamedFromAnotherNamespace()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::N</name>
  <filename>n.html</filename>
</compound>
<compound kind="struct">
  <name>lib::wrapper</name>
  <filename>wrapper.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::s</name>
  <filename>s.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>s.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::s&lt; N &gt;</name>
  <filename>s_n.html</filename>
  <member kind="function">
    <type>void</type><name>a</name>
    <anchorfile>s_n.html</anchorfile><anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::s&lt; const N * &gt;</name>
  <filename>s_cn.html</filename>
  <member kind="function">
    <type>void</type><name>d</name>
    <anchorfile>s_cn.html</anchorfile><anchor>d</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::s&lt; wrapper&lt; T &gt; &gt;</name>
  <filename>s_w.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>w</name>
    <anchorfile>s_w.html</anchorfile><anchor>w</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>user::u1</name>
  <filename>u1.html</filename>
  <base>lib::s&lt;lib::N&gt;</base>
</compound>
<compound kind="struct">
  <name>user::u4</name>
  <filename>u4.html</filename>
  <base>lib::s&lt;const lib::N *&gt;</base>
</compound>
<compound kind="struct">
  <name>user::u5</name>
  <filename>u5.html</filename>
  <base>lib::s&lt;lib::wrapper&lt;int&gt;&gt;</base>
</compound>
<compound kind="struct">
  <name>g1</name>
  <filename>g1.html</filename>
  <base>lib::s&lt;lib::N&gt;</base>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("user::u1::a") == root + "s_n.html#a");
        BOOST_TEST(s.url("user::u1::prim") == "(not found)");
        BOOST_TEST(s.url("user::u4::d") == root + "s_cn.html#d");
        BOOST_TEST(s.url("user::u4::prim") == "(not found)");
        BOOST_TEST(s.url("user::u5::w") == root + "s_w.html#w");
        BOOST_TEST(s.url("user::u5::prim") == "(not found)");
        BOOST_TEST(s.url("g1::a") == root + "s_n.html#a");
        BOOST_TEST(s.url("g1::prim") == "(not found)");
    }

    // A tagfile does not say that a typedef is an alias template, so the
    // one name of its type that names nothing, `U` of `s<U>`, is taken for
    // its parameter when the typedef is written with one argument: the
    // typedef `lib::sa` gets its own `sa.html#sa`, and the base
    // `lib::sa<lib::N>` of `user::u1` is `lib::s<N>`, so `user::u1::a`, a
    // member of `lib::s<N>`, gets `s_n.html#a`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testAliasTemplatesAreTypedefs()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::N</name>
  <filename>n.html</filename>
</compound>
<compound kind="struct">
  <name>lib::s</name>
  <filename>s.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>s.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::s&lt; N &gt;</name>
  <filename>s_n.html</filename>
  <member kind="function">
    <type>void</type><name>a</name>
    <anchorfile>s_n.html</anchorfile><anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>s&lt; U &gt;</type>
    <name>sa</name>
    <anchorfile>sa.html</anchorfile><anchor>sa</anchor>
    <arglist></arglist>
  </member>
</compound>
<compound kind="struct">
  <name>user::u1</name>
  <filename>u1.html</filename>
  <base>lib::sa&lt;lib::N&gt;</base>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::sa") == root + "sa.html#sa");
        BOOST_TEST(s.url("user::u1::a") == root + "s_n.html#a");
    }

    // A specialization with an empty argument list is a specialization, and
    // the primary template is the one with no arguments in its name: `lib::tl` is the
    // primary and `lib::tl<>` the specialization, so the base `tl<int,
    // char>` gets `prim` from `tl.html#prim` and the base `tl<>` gets
    // `empty` from `tl_empty.html#empty`; the typedef `atl`, `tl<int>`, gets
    // `prim` too, and `lib::tl<>`, `lib::tl<>::empty` and `lib::tl::prim`
    // resolve the same way from a reference.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testEmptyArgumentList()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::tl</name>
  <filename>tl.html</filename>
  <templarg>class... Ts</templarg>
  <member kind="function">
    <type>void</type><name>prim</name>
    <anchorfile>tl.html</anchorfile><anchor>prim</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::tl&lt;&gt;</name>
  <filename>tl_empty.html</filename>
  <member kind="function">
    <type>void</type><name>empty</name>
    <anchorfile>tl_empty.html</anchorfile><anchor>empty</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dtl</name>
  <filename>dtl.html</filename>
  <base>tl&lt;int, char&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dtl0</name>
  <filename>dtl0.html</filename>
  <base>tl&lt;&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::ae</name>
  <filename>ae.html</filename>
  <templarg>class... Ts</templarg>
</compound>
<compound kind="struct">
  <name>lib::ae&lt;&gt;</name>
  <filename>ae0.html</filename>
  <member kind="function">
    <type>void</type><name>e0</name>
    <anchorfile>ae0.html</anchorfile><anchor>e0</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::ae&lt; H, Ts... &gt;</name>
  <filename>aeh.html</filename>
  <templarg>class H</templarg>
  <templarg>class... Ts</templarg>
  <member kind="function">
    <type>void</type><name>eh</name>
    <anchorfile>aeh.html</anchorfile><anchor>eh</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::dae</name>
  <filename>dae.html</filename>
  <base>ae&lt;int&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::dae0</name>
  <filename>dae0.html</filename>
  <base>ae&lt;&gt;</base>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>tl&lt;int&gt;</type><name>atl</name>
    <anchorfile>lib.html</anchorfile><anchor>atl</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::dtl::prim") == root + "tl.html#prim");
        BOOST_TEST(s.url("lib::dtl::empty") == "(not found)");
        BOOST_TEST(s.url("lib::dtl0::empty") == root + "tl_empty.html#empty");
        BOOST_TEST(s.url("lib::dtl0::prim") == "(not found)");
        BOOST_TEST(s.url("lib::atl::prim") == root + "tl.html#prim");
        BOOST_TEST(s.url("lib::atl::empty") == "(not found)");
        BOOST_TEST(s.url("lib::dae::eh") == root + "aeh.html#eh");
        BOOST_TEST(s.url("lib::dae0::e0") == root + "ae0.html#e0");

        // A reference tells the two apart the same way
        BOOST_TEST(s.url("lib::tl<>") == root + "tl_empty.html");
        BOOST_TEST(s.url("lib::tl<>::empty") == root + "tl_empty.html#empty");
        BOOST_TEST(s.url("lib::tl<>::prim") == "(not found)");
        BOOST_TEST(s.url("lib::tl") == root + "tl.html");
        BOOST_TEST(s.url("lib::tl::prim") == root + "tl.html#prim");
        BOOST_TEST(s.url("lib::tl::empty") == "(not found)");
    }

    // A written type matches a partial specialization with its template
    // parameters as wildcards, and the most specialized match is chosen: the
    // base `box<int*>` of `lib::pd` gets `get_ptr` from
    // `box_ptr.html#gp` and no `v`, the base `box<const int*>` of
    // `lib::pcd` gets `get_cptr` from `box_cptr.html#gcp`, the typedef
    // `lib::cref`, `box<const int&>`, gets no `v`, `lib::same`,
    // `pair2<int, int>`, gets `sm` from `pair2_same.html#sm` and
    // `lib::diff` gets no `sm`, and the base `box<double>::inner` of
    // `lib::de` gets `deep` from `inner.html#deep`, while `box<int>::inner`
    // of `lib::dei` gets none.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testPartialSpecializationsOfTypedefsAndBases()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class>lib::box::inner</class>
  <member kind="variable">
    <type>T</type><name>v</name>
    <anchorfile>box.html</anchorfile><anchor>v</anchor>
    <arglist></arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>inner.html</filename>
  <member kind="function">
    <type>void</type><name>deep</name>
    <anchorfile>inner.html</anchorfile><anchor>deep</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; T * &gt;</name>
  <filename>box_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="typedef">
    <type>box</type><name>self</name>
    <anchorfile>box_ptr.html</anchorfile><anchor>self</anchor>
    <arglist></arglist>
  </member>
  <member kind="function">
    <type>T *</type><name>get_ptr</name>
    <anchorfile>box_ptr.html</anchorfile><anchor>gp</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; const T * &gt;</name>
  <filename>box_cptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>const T *</type><name>get_cptr</name>
    <anchorfile>box_cptr.html</anchorfile><anchor>gcp</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; const T &amp; &gt;</name>
  <filename>box_cref.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::pair2</name>
  <filename>pair2.html</filename>
  <templarg>class A</templarg>
  <templarg>class B</templarg>
</compound>
<compound kind="struct">
  <name>lib::pair2&lt; T, T &gt;</name>
  <filename>pair2_same.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>sm</name>
    <anchorfile>pair2_same.html</anchorfile><anchor>sm</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::pd</name>
  <filename>pd.html</filename>
  <base>box&lt;int*&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::pcd</name>
  <filename>pcd.html</filename>
  <base>box&lt;const int*&gt;</base>
</compound>
<compound kind="struct">
  <name>lib::de</name>
  <filename>de.html</filename>
  <base>box&lt;double&gt;::inner</base>
</compound>
<compound kind="struct">
  <name>lib::dei</name>
  <filename>dei.html</filename>
  <base>box&lt;int&gt;::inner</base>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>box&lt;const int &amp;&gt;</type><name>cref</name>
    <anchorfile>lib.html</anchorfile><anchor>cref</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>pair2&lt;int, int&gt;</type><name>same</name>
    <anchorfile>lib.html</anchorfile><anchor>same</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>pair2&lt;int, long&gt;</type><name>diff</name>
    <anchorfile>lib.html</anchorfile><anchor>diff</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::pd::get_ptr") == root + "box_ptr.html#gp");
        BOOST_TEST(s.url("lib::pd::v") == "(not found)");
        BOOST_TEST(s.url("lib::pcd::get_cptr") == root + "box_cptr.html#gcp");
        BOOST_TEST(s.url("lib::pcd::get_ptr") == "(not found)");
        BOOST_TEST(s.url("lib::cref::v") == "(not found)");
        BOOST_TEST(s.url("lib::same::sm") == root + "pair2_same.html#sm");
        BOOST_TEST(s.url("lib::diff::sm") == "(not found)");
        BOOST_TEST(s.find("lib::box<T*>::self"));
        BOOST_TEST(s.url("lib::box<T*>::self::get_ptr") ==
            root + "box_ptr.html#gp");
        BOOST_TEST(s.url("lib::box<T*>::self::v") == "(not found)");
        BOOST_TEST(s.url("lib::de::deep") == root + "inner.html#deep");
        BOOST_TEST(s.url("lib::dei::deep") == "(not found)");
    }

    // A typedef to a type with `const` or `volatile` is a way into the
    // members of the type: the typedefs `lib::cw` (`const widget`) and
    // `lib::cw2` (`widget const`) both get `h` from `widget.html#h`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testTypedefOfQualifiedType()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::widget</name>
  <filename>widget.html</filename>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>widget.html</anchorfile><anchor>h</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>const widget</type><name>cw</name>
    <anchorfile>lib.html</anchorfile><anchor>cw</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>widget const</type><name>cw2</name>
    <anchorfile>lib.html</anchorfile><anchor>cw2</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::cw::h") == root + "widget.html#h");
        BOOST_TEST(s.url("lib::cw2::h") == root + "widget.html#h");
    }

    // Enumerators of a scoped enumeration are members of the enumeration:
    // the tagfile writes `lib::color` with the `<enumvalue>` children `red`
    // and `green`, so `lib::color` gets `lib.html#e1`,
    // `lib::color::red` gets `#e1v1`, `lib::color::green` gets `#e1v2`,
    // `lib::red` gets "(not found)", and `lib::color` is a
    // `SymbolKind::Enum`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testScopedEnumerators()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="enumeration">
    <type></type><name>color</name>
    <anchorfile>lib.html</anchorfile><anchor>e1</anchor>
    <arglist></arglist>
    <enumvalue file="lib.html" anchor="e1v1">red</enumvalue>
    <enumvalue file="lib.html" anchor="e1v2">green</enumvalue>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::color") == anchorUrl("e1"));
        BOOST_TEST(s.url("lib::color::red") == anchorUrl("e1v1"));
        BOOST_TEST(s.url("lib::color::green") == anchorUrl("e1v2"));
        BOOST_TEST(s.url("lib::red") == "(not found)");
        BOOST_TEST(s.kindOf("lib::color") == SymbolKind::Enum);
    }

    // Doxygen lists the enumerators of an unscoped enumeration in the
    // enclosing scope, and ties them to it by the anchor: the tagfile writes
    // `lib::mode` with `<anchor>e2</anchor>` and separate
    // `<member kind="enumvalue">` entries `fast` and `slow` with anchors
    // `e2a1` and `e2a2`, so `lib::fast` gets `#e2a1` and
    // `lib::mode::slow` gets `#e2a2`; the stray `lib::stray` with anchor
    // `zzz` gets `#zzz`, and `lib::mode` is a `SymbolKind::Enum`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testUnscopedEnumerators()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="enumeration">
    <type></type><name>mode</name>
    <anchorfile>lib.html</anchorfile><anchor>e2</anchor>
    <arglist></arglist>
  </member>
  <member kind="enumvalue">
    <type></type><name>fast</name>
    <anchorfile>lib.html</anchorfile><anchor>e2a1</anchor>
    <arglist></arglist>
  </member>
  <member kind="enumvalue">
    <type></type><name>slow</name>
    <anchorfile>lib.html</anchorfile><anchor>e2a2</anchor>
    <arglist></arglist>
  </member>
  <member kind="enumvalue">
    <type></type><name>stray</name>
    <anchorfile>lib.html</anchorfile><anchor>zzz</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::fast") == anchorUrl("e2a1"));
        BOOST_TEST(s.url("lib::mode::slow") == anchorUrl("e2a2"));
        BOOST_TEST(s.url("lib::stray") == anchorUrl("zzz"));
        BOOST_TEST(s.kindOf("lib::mode") == SymbolKind::Enum);
    }

    // The namespace Doxygen does not say is inline is found out, and is
    // stepped through like an inline namespace of a corpus: `lib` lists the
    // namespace `lib::v2` and the class `lib::v2::gadget`, so
    // `lib::gadget`, `lib::v2::gadget`, `lib::gadget::run` and
    // `lib::v2::gadget::run` all resolve to `gadget.html` or
    // `gadget.html#r`. The members of `lib` named `gadget` are the one of
    // `v2`, and the members of `v2` named `gadget` are that one alone.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testInferredInlineNamespace()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <namespace>lib::v2</namespace>
  <class>lib::gadget</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class>lib::v2::gadget</class>
</compound>
<compound kind="class">
  <name>lib::v2::gadget</name>
  <filename>gadget.html</filename>
  <member kind="function">
    <type>void</type><name>run</name>
    <anchorfile>gadget.html</anchorfile><anchor>r</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::gadget") == root + "gadget.html");
        BOOST_TEST(s.url("lib::v2::gadget") == root + "gadget.html");
        BOOST_TEST(s.url("lib::gadget::run") == root + "gadget.html#r");
        BOOST_TEST(s.url("lib::v2::gadget::run") == root + "gadget.html#r");
        // Lookup steps into `v2` from `lib`, and into nothing from `v2`
        Node const v2 = s.find("lib::v2");
        Node const lib = s.find("lib");
        BOOST_TEST((v2 && s.view().kind(v2) == SymbolKind::Namespace));
        std::vector<Node> const fromLib = s.view().members(lib, "gadget");
        BOOST_TEST((fromLib.size() == 1 &&
            s.view().parent(fromLib.front()) == v2));
        std::vector<Node> const fromV2 = s.view().members(v2, "gadget");
        BOOST_TEST((fromV2.size() == 1 && fromV2.front() == fromLib.front()));
        BOOST_TEST(s.view().members(v2, "v2").empty());
    }

    // A namespace that holds no class or namespace is an ordinary one: `lib`
    // lists only the namespace `lib::inner`, which holds the function `f`,
    // so `lib::inner::f` gets `inner.html#f` and `lib::f` gets
    // "(not found)".
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testNamespaceWithoutEvidenceIsNotInline()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <namespace>lib::inner</namespace>
</compound>
<compound kind="namespace">
  <name>lib::inner</name>
  <filename>inner.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>inner.html</anchorfile><anchor>f</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::inner::f") == base_.data() + std::string("inner.html#f"));
        BOOST_TEST(s.url("lib::f") == "(not found)");
    }

    // cppreference writes `(T... args)` for every function, which tells
    // nothing about its parameters: the tagfile writes `std::swap` that way,
    // so both `std::swap` and `std::swap(int&, int&)` get `std/swap.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testPlaceholderParametersAreUnknown()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>std</name>
  <filename>std.html</filename>
  <member kind="function">
    <type>void</type><name>swap</name>
    <anchorfile>std/swap.html</anchorfile><anchor></anchor>
    <arglist>(T... args)</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("std::swap") == root + "std/swap.html");
        BOOST_TEST(s.url("std::swap(int&, int&)") == root + "std/swap.html");
    }

    // A parameter list that does not read leaves the parameters unknown: the
    // tagfile writes `lib::weird` with `(@@ not a list`, so both
    // `lib::weird` and `lib::weird(int)` get `lib.html#w`, and the name
    // `isalnum (<cctype>)` still resolves `lib::isalnum` at `lib.html#i`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testUnreadableParametersFallBackToTheName()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>weird</name>
    <anchorfile>lib.html</anchorfile><anchor>w</anchor>
    <arglist>(@@ not a list</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>isalnum (&lt;cctype&gt;)</name>
    <anchorfile>lib.html</anchorfile><anchor>i</anchor>
    <arglist>(T... args)</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::weird") == anchorUrl("w"));
        BOOST_TEST(s.url("lib::weird(int)") == anchorUrl("w"));
        BOOST_TEST(s.url("lib::isalnum") == anchorUrl("i"));
    }

    // Operators and conversions are found as they are in a corpus: the
    // members `operator==`, `operator()`, `operator bool`, the constructor
    // `widget(int)` and the destructor `~widget` of `lib::widget` get
    // `#eq`, `#call`, `#cb`, `#ctor` and `#dtor`, and the constructor's
    // `FunctionClass` is `FunctionClass::Constructor`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testOperatorsAndConversions()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::widget</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>bool</type><name>operator==</name>
    <anchorfile>lib.html</anchorfile><anchor>eq</anchor>
    <arglist>(const widget &amp;rhs) const</arglist>
  </member>
  <member kind="function">
    <type>int</type><name>operator()</name>
    <anchorfile>lib.html</anchorfile><anchor>call</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type></type><name>operator bool</name>
    <anchorfile>lib.html</anchorfile><anchor>cb</anchor>
    <arglist>() const</arglist>
  </member>
  <member kind="function">
    <type></type><name>widget</name>
    <anchorfile>lib.html</anchorfile><anchor>ctor</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type></type><name>~widget</name>
    <anchorfile>lib.html</anchorfile><anchor>dtor</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::widget::operator==") == anchorUrl("eq"));
        BOOST_TEST(s.url("lib::widget::operator()") == anchorUrl("call"));
        BOOST_TEST(s.url("lib::widget::operator bool") == anchorUrl("cb"));
        BOOST_TEST(s.url("lib::widget::widget(int)") == anchorUrl("ctor"));
        BOOST_TEST(s.url("lib::widget::~widget") == anchorUrl("dtor"));
        Node const ctor = s.find("lib::widget::widget");
        BOOST_TEST((ctor && s.view().kind(ctor) == SymbolKind::Function &&
            s.view().function(ctor).funcClass == FunctionClass::Constructor));
    }

    // Namespaces of several tagfiles are one, and the first tagfile that
    // lists a symbol keeps it: the two fixtures at "https://a.example/" and
    // "https://b.example/" both list `lib`, so `lib::f(int)` keeps the first
    // at `https://a.example/a.html#f`, `lib::f(double)` gets
    // `https://b.example/b.html#fd`, `lib::g(int)` gets the first and
    // `lib::h()` the second, and `lib` gets `https://a.example/a.html`.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures; the test then makes
    // a fixed number of lookups.
    void
    testTagfilesShareNamespaces()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>a.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>a.html</anchorfile><anchor>f</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>g</name>
    <anchorfile>a.html</anchorfile><anchor>g</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
</tagfile>
)", "https://a.example/");
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>b.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>b.html</anchorfile><anchor>f</anchor>
    <arglist>(int y)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>b.html</anchorfile><anchor>fd</anchor>
    <arglist>(double y)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>b.html</anchorfile><anchor>h</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)", "https://b.example/");
        BOOST_TEST(s.url("lib::f(int)") == "https://a.example/a.html#f");
        BOOST_TEST(s.url("lib::f(double)") == "https://b.example/b.html#fd");
        BOOST_TEST(s.url("lib::g(int)") == "https://a.example/a.html#g");
        BOOST_TEST(s.url("lib::h()") == "https://b.example/b.html#h");
        BOOST_TEST(s.url("lib") == "https://a.example/a.html");
    }

    // A symbol with no usable anchor file is left out: the namespace `nofile`
    // writes no `<filename>`, so `nofile::nowhere` is no entry of the index,
    // and the member `lib::away` writes a `javascript:` anchor file, so it
    // is no entry either; `lib::here` gets `lib.html#a`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testSymbolsWithoutAnAnchorFileAreLeftOut()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>nofile</name>
  <member kind="function">
    <type>void</type><name>nowhere</name>
    <anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>away</name>
    <anchorfile>javascript:alert(1)</anchorfile><anchor>a</anchor>
    <arglist>()</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>here</name>
    <anchorfile>lib.html</anchorfile><anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::here") == anchorUrl("a"));
        BOOST_TEST(s.url("lib::away") == "(not found)");
        BOOST_TEST(!s.find("nofile::nowhere"));
    }

    // The kind of the symbol a reference names, as `Symbols::kindOf`.
    static
    std::optional<SymbolKind>
    kindOf(Symbols const& s, std::string_view reference)
    {
        return s.kindOf(reference);
    }

    // What MrDocs writes, which is the format of Doxygen: real kinds, every
    // overload with its qualifiers, specializations by their arguments,
    // bases, and the enumerators of both kinds of enumeration. The fixture
    // documents `lib::f` at `lib/f-0d.html`, `lib::box<int>` at
    // `lib/box-08.html`, the typedef `lib::widget_td` as a
    // `SymbolKind::Typedef`, the member `lib::widget::inherited` through
    // the base at `lib/base/inherited.html`, and `lib::widget::color::red`
    // at `lib/widget/color.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testTagfileWrittenByMrdocs()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="struct">lib::base</class>
  <class kind="struct">lib::box</class>
  <class kind="struct">lib::box&lt;int&gt;</class>
  <class kind="class">lib::widget</class>
  <class kind="struct">lib::gadget</class>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib/f-0d.html</anchorfile><anchor/><arglist>(int)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib/f-0f.html</anchorfile><anchor/><arglist>(double)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>g&lt;int&gt;</name>
    <anchorfile>lib/g-01.html</anchorfile><anchor/><arglist>(int)</arglist>
  </member>
  <member kind="typedef">
    <type>widget</type><name>widget_td</name>
    <anchorfile>lib/widget_td.html</anchorfile><anchor/><arglist/>
  </member>
</compound>
<compound kind="struct">
  <name>lib::base</name>
  <filename>lib/base.html</filename>
  <member kind="variable">
    <type>int</type><name>inherited</name>
    <anchorfile>lib/base/inherited.html</anchorfile><anchor/><arglist/>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box</name>
  <filename>lib/box-04.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="struct">
  <name>lib::box&lt;int&gt;</name>
  <filename>lib/box-08.html</filename>
  <member kind="function">
    <type>int</type><name>get_int</name>
    <anchorfile>lib/box-08/get_int.html</anchorfile><anchor/><arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::gadget</name>
  <filename>lib/gadget.html</filename>
  <member kind="function">
    <type>void</type><name>run</name>
    <anchorfile>lib/gadget/run.html</anchorfile><anchor/><arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::widget</name>
  <filename>lib/widget.html</filename>
  <base>lib::base</base>
  <member kind="enumeration">
    <name>color</name>
    <anchorfile>lib/widget/color.html</anchorfile><anchor/><arglist/>
    <enumvalue file="lib/widget/color.html" anchor="">red</enumvalue>
  </member>
  <member kind="enumeration">
    <name>plain</name>
    <anchorfile>lib/widget/plain.html</anchorfile><anchor/><arglist/>
  </member>
  <member kind="enumvalue">
    <name>two</name>
    <anchorfile>lib/widget/plain.html</anchorfile><anchor/><arglist/>
  </member>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>lib/widget/h-07.html</anchorfile><anchor/><arglist>() const</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>lib/widget/h-096.html</anchorfile><anchor/><arglist>() volatile</arglist>
  </member>
</compound>
</tagfile>
)");
        auto const at = [](std::string_view path)
        {
            return std::string(base_) + std::string(path);
        };

        // An overload set is its first overload, and an overload its own
        BOOST_TEST(s.url("lib::f") == at("lib/f-0d.html"));
        BOOST_TEST(s.url("lib::f(int)") == at("lib/f-0d.html"));
        BOOST_TEST(s.url("lib::f(double)") == at("lib/f-0f.html"));
        BOOST_TEST(kindOf(s, "lib::f") == SymbolKind::Function);
        BOOST_TEST(s.url("lib::widget::h") == at("lib/widget/h-07.html"));
        BOOST_TEST(s.url("lib::widget::h() const") == at("lib/widget/h-07.html"));
        BOOST_TEST(s.url("lib::widget::h() volatile") ==
            at("lib/widget/h-096.html"));

        // Specializations are named by their arguments
        BOOST_TEST(s.url("lib::box") == at("lib/box-04.html"));
        BOOST_TEST(s.url("lib::box<int>") == at("lib/box-08.html"));
        BOOST_TEST(s.url("lib::box<int>::get_int") ==
            at("lib/box-08/get_int.html"));
        BOOST_TEST(s.url("lib::g<int>") == at("lib/g-01.html"));

        // Kinds, bases and enumerators
        BOOST_TEST(kindOf(s, "lib::widget") == SymbolKind::Record);
        BOOST_TEST(kindOf(s, "lib::widget_td") == SymbolKind::Typedef);
        BOOST_TEST(s.url("lib::widget::inherited") ==
            at("lib/base/inherited.html"));
        BOOST_TEST(s.url("lib::widget::color::red") ==
            at("lib/widget/color.html"));
        BOOST_TEST(s.url("lib::widget::plain::two") ==
            at("lib/widget/plain.html"));
        BOOST_TEST(s.url("lib::widget::two") == at("lib/widget/plain.html"));

        // `lib::gadget` is a class of `lib` with a compound of its own, and
        // no entry is named `lib::v2`
        BOOST_TEST(s.url("lib::gadget::run") == at("lib/gadget/run.html"));
        BOOST_TEST(!s.find("lib::v2"));
    }

    // Two specializations of one template that both overload a name have
    // overloads of their own, and the name alone is the first of them: the
    // fixture lists `f(int)` and `f(char)` under both `lib::box<int>` and
    // `lib::box<char>`, so each overload gets its own anchor,
    // `lib::box<int>::f` alone gets `box_int.html#ii`, and the two nodes
    // found are distinct functions.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testSpecializationsOverloadingOneName()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>box_int.html</anchorfile><anchor>ii</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>box_int.html</anchorfile><anchor>ic</anchor>
    <arglist>(char x)</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; char &gt;</name>
  <filename>box_char.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>box_char.html</anchorfile><anchor>ci</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>box_char.html</anchorfile><anchor>cc</anchor>
    <arglist>(char x)</arglist>
  </member>
</compound>
</tagfile>
)");
        auto const at = [](std::string_view anchorFile, std::string_view anchor)
        {
            return std::string(base_) + std::string(anchorFile) + "#" +
                std::string(anchor);
        };
        BOOST_TEST(s.url("lib::box<int>::f(int)") == at("box_int.html", "ii"));
        BOOST_TEST(s.url("lib::box<int>::f(char)") == at("box_int.html", "ic"));
        BOOST_TEST(s.url("lib::box<char>::f(int)") == at("box_char.html", "ci"));
        BOOST_TEST(s.url("lib::box<char>::f(char)") == at("box_char.html", "cc"));
        BOOST_TEST(s.url("lib::box<int>::f") == at("box_int.html", "ii"));
        BOOST_TEST(s.url("lib::box<char>::f") == at("box_char.html", "ci"));
        Node const first = s.find("lib::box<int>::f");
        Node const second = s.find("lib::box<char>::f");
        BOOST_TEST((first && s.view().kind(first) == SymbolKind::Function));
        BOOST_TEST((second && s.view().kind(second) == SymbolKind::Function));
        BOOST_TEST((first && second && first != second));
    }

    // A typedef with a type reached only through the bases of a record
    // that lists the typedef as a base resolves once the cycle ends: the
    // typedef `lib::X` is `lib::R::inner`, `lib::R` lists the bases
    // `lib::X` and `lib::B`, and `inner` is a member of `lib::B` alone.
    // Computing the bases of `lib::R` reaches `lib::X`, where the type reaches
    // the bases of `lib::R` again; the target of `lib::X` computed inside
    // that cycle is not kept, so `lib::X::y` finds `lib::B::inner::y`. The
    // tagfile is read with the typedef before the records and after them.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters, twice;
    // the test then makes a fixed number of lookups.
    void
    testAliasInsideBaseCycle()
    {
        std::string_view const records = R"(
<compound kind="class">
  <name>lib::R</name>
  <filename>r.html</filename>
  <base>lib::X</base>
  <base>lib::B</base>
</compound>
<compound kind="class">
  <name>lib::B</name>
  <filename>b.html</filename>
  <class>lib::B::inner</class>
</compound>
<compound kind="class">
  <name>lib::B::inner</name>
  <filename>inner.html</filename>
  <member kind="function">
    <type>void</type><name>y</name>
    <anchorfile>inner.html</anchorfile><anchor>y</anchor>
    <arglist>()</arglist>
  </member>
</compound>
)";
        std::string_view const typedefs = R"(
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>lib::R::inner</type><name>X</name>
    <anchorfile>lib.html</anchorfile><anchor>x</anchor>
    <arglist></arglist>
  </member>
</compound>
)";
        std::string const root(base_);
        for (bool typedefsFirst: {false, true})
        {
            std::string text = "<tagfile>";
            text += typedefsFirst ? typedefs : records;
            text += typedefsFirst ? records : typedefs;
            text += "</tagfile>\n";
            Symbols s;
            s.insert(text);
            BOOST_TEST(s.url("lib::X::y") == root + "inner.html#y");
            BOOST_TEST(s.url("lib::B::inner::y") == root + "inner.html#y");
        }
    }

    // A base or alias that names a symbol of a tagfile read later resolves
    // as it does when that tagfile is read first: the two fixtures are read
    // in both orders, and each order finds `lib2::derived::h` and
    // `lib2::my_w::h` through the member `h()` of `lib::widget`.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures; the test then makes
    // a fixed number of lookups.
    void
    testTagfileOrderDoesNotDecideBases()
    {
        std::string_view const library = R"(<tagfile>
<compound kind="class">
  <name>lib::widget</name>
  <filename>widget.html</filename>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>widget.html</anchorfile><anchor>h</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        std::string_view const user = R"(<tagfile>
<compound kind="class">
  <name>lib2::derived</name>
  <filename>derived.html</filename>
  <base>lib::widget</base>
</compound>
<compound kind="namespace">
  <name>lib2</name>
  <filename>lib2.html</filename>
  <member kind="typedef">
    <type>lib::widget</type><name>my_w</name>
    <anchorfile>lib2.html</anchorfile><anchor>mw</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)";
        for (bool userFirst: {false, true})
        {
            Symbols symbols;
            if (userFirst)
            {
                symbols.insert(user, "https://u.example/");
                symbols.insert(library, "https://l.example/");
            }
            else
            {
                symbols.insert(library, "https://l.example/");
                symbols.insert(user, "https://u.example/");
            }
            BOOST_TEST(symbols.find("lib2::derived::h"));
            BOOST_TEST(symbols.find("lib2::my_w::h"));
        }
    }

    // Reads two tagfiles into one index in the order `firstFirst` says,
    // each under its own base URL, and returns the index. Reading both
    // orders checks a result computed before the entry it names arrives
    // against the one computed after it.
    static
    Symbols
    readInOrder(
        std::string_view const first,
        std::string_view const second,
        bool const firstFirst)
    {
        Symbols symbols;
        if (firstFirst)
        {
            symbols.insert(first, "https://a.example/");
            symbols.insert(second, "https://b.example/");
        }
        else
        {
            symbols.insert(second, "https://b.example/");
            symbols.insert(first, "https://a.example/");
        }
        return symbols;
    }

    // A base read before the class it names is answered when that class
    // arrives: `lib::derived` writes `<base>middle</base>` in one tagfile
    // and `lib::middle` is listed by another, and in both orders the
    // member `lib::derived::m` is the `m` of `lib::middle`.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures, twice; the test
    // then makes a fixed number of lookups.
    void
    testPendingBaseIsAnswered()
    {
        std::string_view const user = R"(<tagfile>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>middle</base>
</compound>
</tagfile>
)";
        std::string_view const library = R"(<tagfile>
<compound kind="class">
  <name>lib::middle</name>
  <filename>middle.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>middle.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        for (bool userFirst: {true, false})
        {
            Symbols const symbols = readInOrder(user, library, userFirst);
            BOOST_TEST(symbols.url("lib::derived::m") ==
                "https://b.example/middle.html#m");
        }
    }

    // A base that picks a specialization is answered when the
    // specialization arrives, whichever tagfile comes first:
    // `lib::derived` writes `<base>box&lt; int &gt;</base>` and
    // `lib::pointer` writes `<base>box&lt; int * &gt;</base>` in one
    // tagfile, another lists `lib::box`, the partial `lib::box<T*>` and the
    // explicit `lib::box<char>`, and a third, read last, the explicit
    // `lib::box<int>`. Read after the second, the base `box<int>` stops at
    // `lib::box<char>` when it looks up `box`, so only the arguments it
    // looked for tell it that `lib::box<int>` arrived. In both orders of
    // the first two tagfiles `lib::derived::m` is the `m` of
    // `lib::box<int>` and `lib::pointer::p` the `p` of `lib::box<T*>`.
    //
    // # Complexity
    //
    // O(n) to read and index the three fixtures, twice; the
    // test then makes a fixed number of lookups.
    void
    testPendingSpecializationBaseIsAnswered()
    {
        std::string_view const user = R"(<tagfile>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>box&lt; int &gt;</base>
</compound>
<compound kind="class">
  <name>lib::pointer</name>
  <filename>pointer.html</filename>
  <base>box&lt; int * &gt;</base>
</compound>
</tagfile>
)";
        std::string_view const library = R"(<tagfile>
<compound kind="class">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="class">
  <name>lib::box&lt; T * &gt;</name>
  <filename>box_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>p</name>
    <anchorfile>box_ptr.html</anchorfile><anchor>p</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::box&lt; char &gt;</name>
  <filename>box_char.html</filename>
</compound>
</tagfile>
)";
        std::string_view const extra = R"(<tagfile>
<compound kind="class">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>box_int.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        for (bool userFirst: {true, false})
        {
            Symbols symbols = readInOrder(user, library, userFirst);
            symbols.insert(extra, "https://c.example/");
            BOOST_TEST(symbols.url("lib::derived::m") ==
                "https://c.example/box_int.html#m");
            BOOST_TEST(symbols.url("lib::pointer::p") ==
                "https://b.example/box_ptr.html#p");
        }
    }

    // A pick into a class template is made again when a partial
    // specialization becomes one it can pick: one tagfile lists `lib::box`,
    // with the parameters `T` and `U`, the partial `lib::box<T*, word>`
    // and `lib::derived`, written with the base `box&lt; int *, int &gt;`,
    // and another the typedef `lib::word` of `int`. Until `word` arrives
    // the pattern `<T*, word>` names a type nothing lists, which `int`
    // does not match, so the base picks `lib::box`. Once it arrives the
    // pattern is `<T*, int>` and the base picks the partial, as it does
    // when that tagfile is read first. The base never searched the name
    // `word`, so only its read of the set of `box` tells it that the set
    // changed. In both orders `lib::derived::p` is the `p` of the partial.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures, twice; the test
    // then makes a fixed number of lookups.
    void
    testPickBeforePartialSpecialization()
    {
        std::string_view const user = R"(<tagfile>
<compound kind="class">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <templarg>class U</templarg>
</compound>
<compound kind="class">
  <name>lib::box&lt; T *, word &gt;</name>
  <filename>box_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>p</name>
    <anchorfile>box_ptr.html</anchorfile><anchor>p</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>box&lt; int *, int &gt;</base>
</compound>
</tagfile>
)";
        std::string_view const library = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>int</type><name>word</name>
    <anchorfile>lib.html</anchorfile><anchor>word</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)";
        Symbols const userFirst = readInOrder(user, library, true);
        Symbols const libraryFirst = readInOrder(user, library, false);
        std::string const before = userFirst.url("lib::derived::p");
        std::string const after = libraryFirst.url("lib::derived::p");
        BOOST_TEST(before == after);
        BOOST_TEST(after == "https://a.example/box_ptr.html#p");
    }

    // A pick that guessed is made again when an explicit specialization
    // with other arguments becomes the guess: one tagfile lists
    // `lib::pair`, with the parameters `T` and `U` and no default, the
    // explicit `lib::pair<word, char>` and `lib::derived`, written with the
    // base `pair&lt; int &gt;`, and another the typedef `lib::word` of
    // `int`. The base names fewer arguments than `pair` has parameters, so
    // its pick guesses among every explicit specialization. Until `word`
    // arrives no specialization starts with `int`, and the base picks
    // `lib::pair`; once it arrives `lib::pair<int, char>` is the guess, as
    // it is when that tagfile is read first. The base never searched the
    // name `word` nor looked for the arguments `<int, char>`, so only its
    // read of every explicit specialization tells it that the guess
    // changed. In both orders `lib::derived::m` is the `m` of
    // `lib::pair<word, char>`.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures, twice; the test
    // then makes a fixed number of lookups.
    void
    testGuessBeforeExplicitSpecialization()
    {
        std::string_view const user = R"(<tagfile>
<compound kind="class">
  <name>lib::pair</name>
  <filename>pair.html</filename>
  <templarg>class T</templarg>
  <templarg>class U</templarg>
</compound>
<compound kind="class">
  <name>lib::pair&lt; word, char &gt;</name>
  <filename>pair_wc.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>pair_wc.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>pair&lt; int &gt;</base>
</compound>
</tagfile>
)";
        std::string_view const library = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>int</type><name>word</name>
    <anchorfile>lib.html</anchorfile><anchor>word</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)";
        Symbols const userFirst = readInOrder(user, library, true);
        Symbols const libraryFirst = readInOrder(user, library, false);
        std::string const before = userFirst.url("lib::derived::m");
        std::string const after = libraryFirst.url("lib::derived::m");
        BOOST_TEST(before == after);
        BOOST_TEST(after == "https://a.example/pair_wc.html#m");
    }

    // A base names the closer class of its name once that one arrives: `lib::detail::derived` writes `<base>middle</base>`
    // next to `lib::middle`, and `lib::detail::middle` comes in another
    // tagfile. Read first, the base is `lib::middle`; once
    // `lib::detail::middle` arrives it is `lib::detail::middle`, as it is
    // when that tagfile is read first.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures, twice; the test
    // then makes a fixed number of lookups.
    void
    testCloserClassTakesTheBase()
    {
        std::string_view const user = R"(<tagfile>
<compound kind="class">
  <name>lib::middle</name>
  <filename>middle.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>middle.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::detail::derived</name>
  <filename>derived.html</filename>
  <base>middle</base>
</compound>
</tagfile>
)";
        std::string_view const library = R"(<tagfile>
<compound kind="class">
  <name>lib::detail::middle</name>
  <filename>detail_middle.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>detail_middle.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        for (bool userFirst: {true, false})
        {
            Symbols const symbols = readInOrder(user, library, userFirst);
            BOOST_TEST(symbols.url("lib::detail::derived::m") ==
                "https://b.example/detail_middle.html#m");
            BOOST_TEST(symbols.url("lib::middle::m") ==
                "https://a.example/middle.html#m");
        }
    }

    // An alias read before the class its type names is answered when that
    // class arrives: the typedef `lib::middle_t` has the type `middle` in
    // one tagfile and `lib::middle` is listed by another, and in both
    // orders `lib::middle_t::m` is the `m` of `lib::middle`.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures, twice; the test
    // then makes a fixed number of lookups.
    void
    testPendingAliasTargetIsAnswered()
    {
        std::string_view const user = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>middle</type><name>middle_t</name>
    <anchorfile>lib.html</anchorfile><anchor>mt</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)";
        std::string_view const library = R"(<tagfile>
<compound kind="class">
  <name>lib::middle</name>
  <filename>middle.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>middle.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        for (bool userFirst: {true, false})
        {
            Symbols const symbols = readInOrder(user, library, userFirst);
            BOOST_TEST(symbols.url("lib::middle_t::m") ==
                "https://b.example/middle.html#m");
        }
    }

    // An index takes a tagfile after it answered lookups, and the new
    // tagfile completes the names the first one left unresolved: the
    // first tagfile lists `lib::derived` with the base `middle`, the
    // typedef `lib::middle_t` of `middle` and the class template
    // `lib::box`, and the second lists `lib::middle` with the member `n`
    // and the explicit specialization `lib::box<int>`. Between the two
    // calls, `lib::derived::m` is found, `lib::derived::n` and
    // `lib::middle_t::n` are not, and `lib::box<int>` is the page of
    // `lib::box`; after the second, both members are found through
    // `lib::middle` and `lib::box<int>` has its own page.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures; the test then
    // makes a fixed number of lookups.
    void
    testTagfileAddedLaterResolvesEarlierNames()
    {
        std::string_view const libTagfile = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>middle</type><name>middle_t</name>
    <anchorfile>lib.html</anchorfile><anchor>mt</anchor>
    <arglist></arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>middle</base>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>derived.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
</compound>
</tagfile>
)";
        std::string_view const extraTagfile = R"(<tagfile>
<compound kind="class">
  <name>lib::middle</name>
  <filename>middle.html</filename>
  <member kind="function">
    <type>void</type><name>n</name>
    <anchorfile>middle.html</anchorfile><anchor>n</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
</compound>
</tagfile>
)";
        detail::tagfile::TagfileIndex index;
        BOOST_TEST(index.insert(libTagfile, "https://lib.org/").has_value());
        BOOST_TEST(tagfileUrl(index, "lib::derived::m"));
        BOOST_TEST(!tagfileUrl(index, "lib::derived::n"));
        BOOST_TEST(!tagfileUrl(index, "lib::middle_t::n"));
        BOOST_TEST(tagfileUrl(index, "lib::box<int>") == "https://lib.org/box.html");
        BOOST_TEST(index.insert(extraTagfile, "https://extra.org/").has_value());
        BOOST_TEST(tagfileUrl(index, "lib::derived::n") ==
            "https://extra.org/middle.html#n");
        BOOST_TEST(tagfileUrl(index, "lib::middle_t::n") ==
            "https://extra.org/middle.html#n");
        BOOST_TEST(tagfileUrl(index, "lib::box<int>") ==
            "https://extra.org/box_int.html");
    }

    // One tagfile that holds the compounds of two, those of `first` before
    // those of `second`: the text between `<tagfile>` and `</tagfile>` of
    // each, joined. An index that reads it answers as if the two tagfiles
    // were read at once.
    //
    // # Example
    // @code{.cpp}
    // std::string const both = oneTagfile(
    //     "<tagfile><compound kind=\"class\"><name>a</name></compound></tagfile>",
    //     "<tagfile><compound kind=\"class\"><name>b</name></compound></tagfile>");
    // assert(both == "<tagfile><compound kind=\"class\"><name>a</name>"
    //     "</compound><compound kind=\"class\"><name>b</name></compound>"
    //     "</tagfile>");
    // @endcode
    //
    // The tests that add a tagfile to an index that already answered
    // lookups compare its answers with those of an index of this text.
    //
    // # Complexity
    // Linear in the length of the two texts.
    static
    std::string
    oneTagfile(std::string_view const first, std::string_view const second)
    {
        auto const inner = [](std::string_view const text)
        {
            std::string_view const open = "<tagfile>";
            std::size_t const begin = text.find(open) + open.size();
            std::size_t const end = text.rfind("</tagfile>");
            return text.substr(begin, end - begin);
        };
        std::string text = "<tagfile>";
        text += inner(first);
        text += inner(second);
        text += "</tagfile>";
        return text;
    }

    // A scope one tagfile only implies takes the kind of the compound a
    // later tagfile lists for it: the first tagfile lists the class
    // `lib::thing::inner` and no compound `lib::thing`, and the second
    // lists the class `lib::thing` with the base `lib::base_t`, whose
    // member is `n`. In both orders, `lib::thing` has the page of its
    // compound, `lib::thing::n` is the `n` of `lib::base_t`, and
    // `lib::thing::inner` keeps its page.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures, twice; the test
    // then makes a fixed number of lookups.
    void
    testInferredNamespaceTakesTheKindOfItsCompound()
    {
        std::string_view const inner = R"(<tagfile>
<compound kind="class">
  <name>lib::thing::inner</name>
  <filename>inner.html</filename>
</compound>
</tagfile>
)";
        std::string_view const thing = R"(<tagfile>
<compound kind="class">
  <name>lib::thing</name>
  <filename>thing.html</filename>
  <base>lib::base_t</base>
</compound>
<compound kind="class">
  <name>lib::base_t</name>
  <filename>base_t.html</filename>
  <member kind="function">
    <type>void</type><name>n</name>
    <anchorfile>base_t.html</anchorfile><anchor>n</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        Symbols const innerFirst = readInOrder(inner, thing, true);
        Symbols const thingFirst = readInOrder(inner, thing, false);
        for (std::string_view const name:
            {"lib::thing", "lib::thing::n", "lib::thing::inner"})
        {
            std::string const before = innerFirst.url(name);
            std::string const after = thingFirst.url(name);
            BOOST_TEST(before == after);
        }
        BOOST_TEST(innerFirst.url("lib::thing") ==
            "https://b.example/thing.html");
        BOOST_TEST(innerFirst.url("lib::thing::n") ==
            "https://b.example/base_t.html#n");
        BOOST_TEST(innerFirst.url("lib::thing::inner") ==
            "https://a.example/inner.html");
        BOOST_TEST(innerFirst.index().size() == thingFirst.index().size());
    }

    // A name that searched a scope one tagfile only implies is read again
    // when a later tagfile lists the scope as a class. The first tagfile
    // lists the classes `lib::thing::inner` and `lib::box<int>::inner`,
    // so `lib::thing` and `lib::box<int>` are namespaces, and names them
    // from outside and inside: the class `lib::user` with
    // `<base>thing</base>`, the typedef `lib::thing_t` of `lib::thing`,
    // the class `lib::puser` with `<base>box<int></base>`, the typedef
    // `lib::box_t` of `lib::box<int>`, the class `lib::outer` with
    // `<base>lib::thing::y</base>`, and the class `lib::thing::inner2`
    // with `<base>y</base>`. The second tagfile lists the class
    // `lib::thing` and the specialization `lib::box<int>`, both with the
    // base `lib::base`, whose members are the function `x` and the class
    // `y` with the function `z`. In both orders of two `insert` calls,
    // `lib::user::x`, `lib::thing_t::x`, `lib::puser::x`, `lib::box_t::x`,
    // `lib::outer::z` and `lib::thing::inner2::z` resolve as they do in an
    // index that reads the two texts as one tagfile.
    //
    // # Complexity
    //
    // O(n) to read and index both fixtures, four times; the
    // test then makes a fixed number of lookups.
    void
    testNamesReachAnInferredNamespace()
    {
        std::string_view const implying = R"(<tagfile>
<compound kind="class">
  <name>lib::thing::inner</name>
  <filename>inner.html</filename>
</compound>
<compound kind="class">
  <name>lib::user</name>
  <filename>user.html</filename>
  <base>thing</base>
</compound>
<compound kind="class">
  <name>lib::box&lt; int &gt;::inner</name>
  <filename>box_inner.html</filename>
</compound>
<compound kind="class">
  <name>lib::puser</name>
  <filename>puser.html</filename>
  <base>box&lt; int &gt;</base>
</compound>
<compound kind="class">
  <name>lib::thing::inner2</name>
  <filename>inner2.html</filename>
  <base>y</base>
</compound>
<compound kind="class">
  <name>lib::outer</name>
  <filename>outer.html</filename>
  <base>lib::thing::y</base>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>lib::box&lt; int &gt;</type><name>box_t</name>
    <anchorfile>lib.html</anchorfile><anchor>box_t</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>lib::thing</type><name>thing_t</name>
    <anchorfile>lib.html</anchorfile><anchor>thing_t</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)";
        std::string_view const listing = R"(<tagfile>
<compound kind="class">
  <name>lib::thing</name>
  <filename>thing.html</filename>
  <base>lib::base</base>
</compound>
<compound kind="class">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="class">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
  <base>lib::base</base>
</compound>
<compound kind="class">
  <name>lib::base</name>
  <filename>base.html</filename>
  <member kind="function">
    <type>void</type><name>x</name>
    <anchorfile>base.html</anchorfile><anchor>x</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::base::y</name>
  <filename>y.html</filename>
  <member kind="function">
    <type>void</type><name>z</name>
    <anchorfile>y.html</anchorfile><anchor>z</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        for (bool implyingFirst: {true, false})
        {
            std::string_view const first = implyingFirst ? implying : listing;
            std::string_view const second = implyingFirst ? listing : implying;
            Symbols added;
            added.insert(first);
            added.insert(second);
            Symbols once;
            once.insert(oneTagfile(first, second));
            for (std::string_view const name:
                {"lib::thing", "lib::user::x", "lib::thing_t::x",
                 "lib::box<int>", "lib::puser::x", "lib::box_t::x",
                 "lib::thing::inner2::z", "lib::outer::z"})
            {
                std::string const separate = added.url(name);
                std::string const together = once.url(name);
                BOOST_TEST(separate == together);
            }
            BOOST_TEST(added.url("lib::user::x") ==
                "https://example.org/ref/base.html#x");
            BOOST_TEST(added.url("lib::thing_t::x") ==
                "https://example.org/ref/base.html#x");
            BOOST_TEST(added.url("lib::box_t::x") ==
                "https://example.org/ref/base.html#x");
            BOOST_TEST(added.url("lib::outer::z") ==
                "https://example.org/ref/y.html#z");
            BOOST_TEST(added.url("lib::thing::inner2::z") ==
                "https://example.org/ref/y.html#z");
        }
    }

    // A tagfile that fails adds nothing: the index read the first tagfile,
    // which lists `lib::widget`, and then a second: its first compound
    // `lib::extra` is well formed, and its second holds a member with an
    // element inside its `<name>`. The second `insert` fails, and the index
    // answers as one that read the first tagfile alone, with no
    // `lib::extra`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixtures; the test then
    // makes a fixed number of lookups.
    void
    testFailedAddLeavesIndexUnchanged()
    {
        std::string_view const good = R"(<tagfile>
<compound kind="class">
  <name>lib::widget</name>
  <filename>widget.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>widget.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        std::string_view const bad = R"(<tagfile>
<compound kind="class">
  <name>lib::extra</name>
  <filename>extra.html</filename>
  <member kind="function">
    <type>void</type><name>e</name>
    <anchorfile>extra.html</anchorfile><anchor>e</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::broken</name>
  <filename>broken.html</filename>
  <member kind="function">
    <type>void</type><name>b<b>old</b></name>
    <anchorfile>broken.html</anchorfile><anchor>b</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        detail::tagfile::TagfileIndex alone;
        BOOST_TEST(alone.insert(good, base_).has_value());
        detail::tagfile::TagfileIndex index;
        BOOST_TEST(index.insert(good, base_).has_value());
        BOOST_TEST(!index.insert(bad, "https://bad.example/").has_value());
        BOOST_TEST(index.size() == alone.size());
        BOOST_TEST(!tagfileUrl(index, "lib::extra"));
        BOOST_TEST(!tagfileUrl(index, "lib::extra::e"));
        BOOST_TEST(!tagfileUrl(index, "lib::broken"));
        for (std::string_view const name: {"lib::widget", "lib::widget::m"})
        {
            std::optional<std::string> const found = tagfileUrl(index, name);
            std::optional<std::string> const expected = tagfileUrl(alone, name);
            BOOST_TEST(found == expected);
        }
        BOOST_TEST(index.insert(good, "https://next.example/").has_value());
    }

    // A match recorded by one tagfile is extracted by the next: the
    // first tagfile lists `lib::derived2` with the base `middle_t`, a
    // typedef of `middle`, and the second lists `lib::middle` with the
    // member `n`. The base of `lib::derived2` reads the target of
    // `lib::middle_t`, so when `lib::middle` arrives the target changes and
    // the bases follow: `lib::derived2::n` is the `n` of `lib::middle`, as
    // in an index that reads the two texts as one tagfile.
    //
    // # Complexity
    //
    // O(n) to read and index the fixtures twice; the test then
    // makes a fixed number of lookups.
    void
    testMatchAcrossTagfiles()
    {
        std::string_view const first = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>middle</type><name>middle_t</name>
    <anchorfile>lib.html</anchorfile><anchor>mt</anchor>
    <arglist></arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::derived2</name>
  <filename>derived2.html</filename>
  <base>middle_t</base>
</compound>
</tagfile>
)";
        std::string_view const second = R"(<tagfile>
<compound kind="class">
  <name>lib::middle</name>
  <filename>middle.html</filename>
  <member kind="function">
    <type>void</type><name>n</name>
    <anchorfile>middle.html</anchorfile><anchor>n</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        Symbols later;
        later.insert(first);
        BOOST_TEST(later.url("lib::derived2::n") == "(not found)");
        later.insert(second);
        Symbols once;
        once.insert(oneTagfile(first, second));
        std::string const found = later.url("lib::derived2::n");
        std::string const expected = once.url("lib::derived2::n");
        BOOST_TEST(found == expected);
        BOOST_TEST(found == std::string(base_) + "middle.html#n");
    }

    // An inline namespace one tagfile reveals sees through to the entries
    // an earlier tagfile added: the first tagfile lists the class
    // `lib::v2::gadget` with the member `m`, and `lib::user` with the base
    // `lib::gadget`; the second lists the namespaces `lib`, which lists
    // `lib::gadget` and `lib::v2`, and `lib::v2`, which lists
    // `lib::v2::gadget`, so `lib::v2` is inline. After the second tagfile,
    // `lib::gadget` and `lib::user::m` are found through `lib::v2`, as in
    // an index that reads the two texts as one tagfile.
    //
    // # Complexity
    //
    // O(n) to read and index the fixtures twice; the test then
    // makes a fixed number of lookups.
    void
    testInlineNamespaceSeesThroughEarlierEntries()
    {
        std::string_view const first = R"(<tagfile>
<compound kind="class">
  <name>lib::v2::gadget</name>
  <filename>gadget.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>gadget.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::user</name>
  <filename>user.html</filename>
  <base>lib::gadget</base>
</compound>
</tagfile>
)";
        std::string_view const second = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::gadget</class>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::gadget</class>
</compound>
</tagfile>
)";
        Symbols later;
        later.insert(first);
        BOOST_TEST(later.url("lib::user::m") == "(not found)");
        later.insert(second);
        Symbols once;
        once.insert(oneTagfile(first, second));
        for (std::string_view const name: {"lib::gadget", "lib::user::m"})
        {
            std::string const found = later.url(name);
            std::string const expected = once.url(name);
            BOOST_TEST(found == expected);
        }
        BOOST_TEST(later.url("lib::user::m") ==
            std::string(base_) + "gadget.html#m");
    }

    // An inline namespace stays one when a later tagfile lists a class with
    // its name: the first tagfile shows that `lib::v2` is inline, and the
    // second lists the class `lib::v2` with the member `m`. The compound of
    // the first named the entry, so the entry stays a namespace,
    // `lib::gadget` is still found through it, and the member joins it.
    //
    // # Complexity
    //
    // O(n) to read and index the fixtures; the test then makes a fixed
    // number of lookups.
    void
    testInlineNamespaceIsNoClassOfALaterTagfile()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::gadget</class>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::gadget</class>
</compound>
<compound kind="class">
  <name>lib::v2::gadget</name>
  <filename>gadget.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(s.url("lib::gadget") == std::string(base_) + "gadget.html");
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::v2</name>
  <filename>v2_class.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>v2_class.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        Node const v2 = detail::findByQualifiedName(s.index(), "lib::v2");
        BOOST_TEST((s.index().kind(v2) == SymbolKind::Namespace));
        BOOST_TEST(s.url("lib::v2") == std::string(base_) + "v2.html");
        BOOST_TEST(s.url("lib::gadget") == std::string(base_) + "gadget.html");
        BOOST_TEST(s.url("lib::m") ==
            std::string(base_) + "v2_class.html#m");
    }

    // An array parameter of a reference and of a tagfile is a pointer to its
    // elements, so the type of the elements tells `h(int x[])` from
    // `h(long x[])`, and `h(long* x)` is the second one too.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture; the test then makes a fixed
    // number of lookups.
    void
    testArrayParametersOfOverloads()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>lib.html</anchorfile><anchor>int</anchor>
    <arglist>(int x[])</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>lib.html</anchorfile><anchor>long</anchor>
    <arglist>(long x[])</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>lib.html</anchorfile><anchor>argv</anchor>
    <arglist>(char *argv[])</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>h</name>
    <anchorfile>lib.html</anchorfile><anchor>callback</anchor>
    <arglist>(int(*g)(long))</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const page = std::string(base_) + "lib.html#";
        BOOST_TEST(s.url("lib::h(int x[])") == page + "int");
        BOOST_TEST(s.url("lib::h(int*)") == page + "int");
        BOOST_TEST(s.url("lib::h(long x[])") == page + "long");
        BOOST_TEST(s.url("lib::h(long x[4])") == page + "long");
        BOOST_TEST(s.url("lib::h(long* x)") == page + "long");
        BOOST_TEST(s.url("lib::h(char* argv[])") == page + "argv");
        BOOST_TEST(s.url("lib::h(char**)") == page + "argv");
        // A function parameter is a pointer to the function
        BOOST_TEST(s.url("lib::h(int g(long))") == page + "callback");
        BOOST_TEST(s.url("lib::h(int (*)(long))") == page + "callback");
    }

    // A member a later tagfile lists again is left out, so the earlier
    // tagfile wins: the first tagfile lists `lib::f(int x)` at `a.html`,
    // and the second lists `lib::f(int x)` at `b.html` and `lib::g()`. The
    // index keeps the `f` of `a.html` and adds `g`, as an index that reads
    // the two texts as one tagfile does.
    //
    // # Complexity
    //
    // O(n) to read and index the fixtures twice; the test then
    // makes a fixed number of lookups.
    void
    testDuplicateOfLaterTagfileIsLeftOut()
    {
        std::string_view const first = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>a.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>a.html</anchorfile><anchor>f</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
</tagfile>
)";
        std::string_view const second = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>b.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>b.html</anchorfile><anchor>f</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>g</name>
    <anchorfile>b.html</anchorfile><anchor>g</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        Symbols later;
        later.insert(first);
        later.insert(second);
        Symbols once;
        once.insert(oneTagfile(first, second));
        for (std::string_view const name: {"lib::f(int)", "lib::g"})
        {
            std::string const found = later.url(name);
            std::string const expected = once.url(name);
            BOOST_TEST(found == expected);
        }
        BOOST_TEST(later.url("lib::f(int)") == std::string(base_) + "a.html#f");
        BOOST_TEST(later.index().size() == once.index().size());
        BOOST_TEST(later.index().size() == 3);
    }

    // A class template two tagfiles list keeps the texts of the first: each
    // tagfile writes `lib::box` with `<templarg>class T</templarg>` and
    // `<base>lib::base_t</base>`, and after both the entry of `lib::box`
    // keeps one parameter text and one base text, and its template
    // signature one parameter. Without `EntryFlags::compoundRead`, the second
    // compound would append its texts to those of the first.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture twice; the test then
    // makes a fixed number of reads.
    void
    testCompoundReadKeepsFirstTexts()
    {
        std::string_view const tagfile = R"(<tagfile>
<compound kind="class">
  <name>lib::base_t</name>
  <filename>base_t.html</filename>
</compound>
<compound kind="class">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <base>lib::base_t</base>
</compound>
</tagfile>
)";
        detail::tagfile::TagfileIndex index;
        BOOST_TEST(index.insert(tagfile, base_).has_value());
        BOOST_TEST(index.insert(tagfile, base_).has_value());
        Optional<detail::tagfile::EntryIndex> const box =
            detail::findByQualifiedName(index, "lib::box");
        BOOST_TEST(box.has_value());
        if (!box)
        {
            return;
        }
        std::vector<std::string_view> const params =
            TagfileIndexTestAccess::templateParameterTexts(index, *box);
        std::vector<std::string_view> const bases =
            TagfileIndexTestAccess::baseTexts(index, *box);
        BOOST_TEST(params == std::vector<std::string_view>{"class T"});
        BOOST_TEST(bases == std::vector<std::string_view>{"lib::base_t"});
        BOOST_TEST(index.templ(box).params.size() == 1);
        BOOST_TEST(index.bases(box).size() == 1);
    }

    // A lookup that goes through a chain of 20 aliases reaches the end of it:
    // the specializations of `lib::box` are `box<lib::a0>` to `box<lib::a19>`, where
    // `lib::a19` is a typedef of `lib::s19`, each other `lib::a<i>` is a
    // typedef written `a<i+1>::up`, and `lib::s<i>::up` is a typedef of
    // `lib::s<i-1>`, so `lib::a<i>` names `lib::s<i>`. `lib::box<lib::a<i>>`
    // and `lib::box<lib::s<i>>` both get `box_a<i>.html` for every i.
    //
    // # Complexity
    //
    // O(n) to write and index the fixture of n characters; the test then
    // makes a fixed number of lookups, each of which follows every typedef.
    void
    testLongChainOfAliasesReachesItsEnd()
    {
        int const length = 20;
        std::string text = "<tagfile>\n"
            "<compound kind=\"struct\"><name>lib::box</name>"
            "<filename>box.html</filename>"
            "<templarg>class T</templarg></compound>\n";
        for (int i = 0; i < length; ++i)
        {
            std::string const n = std::to_string(i);
            text += "<compound kind=\"struct\"><name>lib::box&lt; lib::a" +
                n + " &gt;</name><filename>box_a" + n +
                ".html</filename></compound>\n";
        }
        text += "<compound kind=\"namespace\"><name>lib</name>"
            "<filename>lib.html</filename>\n";
        for (int i = 0; i < length; ++i)
        {
            std::string const n = std::to_string(i);
            std::string const type = i + 1 == length
                ? "lib::s" + n
                : "a" + std::to_string(i + 1) + "::up";
            text += "<member kind=\"typedef\"><type>" + type +
                "</type><name>a" + n + "</name><anchorfile>lib.html"
                "</anchorfile><anchor>a" + n + "</anchor><arglist/>"
                "</member>\n";
        }
        text += "</compound>\n";
        for (int i = 0; i < length; ++i)
        {
            std::string const n = std::to_string(i);
            text += "<compound kind=\"struct\"><name>lib::s" + n +
                "</name><filename>s" + n + ".html</filename>\n";
            if (i > 0)
            {
                text += "<member kind=\"typedef\"><type>lib::s" +
                    std::to_string(i - 1) + "</type><name>up</name>"
                    "<anchorfile>s" + n + ".html</anchorfile><anchor>up"
                    "</anchor><arglist/></member>\n";
            }
            text += "</compound>\n";
        }
        text += "</tagfile>\n";
        Symbols s;
        s.insert(text);
        std::string const root(base_);
        for (int i = 0; i < length; ++i)
        {
            std::string const n = std::to_string(i);
            std::string const page = root + "box_a" + n + ".html";
            BOOST_TEST(s.url("lib::box<lib::a" + n + ">") == page);
            BOOST_TEST(s.url("lib::box<lib::s" + n + ">") == page);
        }
    }

    // The records of a cycle of names: `lib::R` lists the bases
    // `lib::X` and `lib::B`, and `lib::B`, `lib::P1` and `lib::P2` each
    // hold a typedef `inner`. `testNamesNamingEachOtherEnd` and
    // `testCycleKeepsItsAnswers` read it.
    static constexpr std::string_view cycleRecords_ = R"(
<compound kind="class">
  <name>lib::R</name>
  <filename>r.html</filename>
  <base>lib::X</base>
  <base>lib::B</base>
</compound>
<compound kind="class">
  <name>lib::B</name>
  <filename>b.html</filename>
  <member kind="typedef">
    <type>lib::P1</type><name>inner</name>
    <anchorfile>b.html</anchorfile><anchor>inner</anchor><arglist/>
  </member>
</compound>
<compound kind="class">
  <name>lib::P1</name>
  <filename>p1.html</filename>
  <member kind="typedef">
    <type>lib::P2</type><name>inner</name>
    <anchorfile>p1.html</anchorfile><anchor>inner</anchor><arglist/>
  </member>
  <member kind="function">
    <type>void</type><name>which</name>
    <anchorfile>p1.html</anchorfile><anchor>which</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::P2</name>
  <filename>p2.html</filename>
  <member kind="typedef">
    <type>lib::P1</type><name>inner</name>
    <anchorfile>p2.html</anchorfile><anchor>inner</anchor><arglist/>
  </member>
  <member kind="function">
    <type>void</type><name>which</name>
    <anchorfile>p2.html</anchorfile><anchor>which</anchor>
    <arglist>()</arglist>
  </member>
</compound>
)";

    // The typedef that closes the cycle of `cycleRecords_`: `lib::X` is
    // written `lib::R::inner`, so its target depends on the bases of `lib::R`
    static constexpr std::string_view cycleTypedef_ = R"(
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>lib::R::inner</type><name>X</name>
    <anchorfile>lib.html</anchorfile><anchor>x</anchor><arglist/>
  </member>
</compound>
)";

    // A lookup of two names that depend on each other ends: `lib::R`
    // lists the bases `lib::X` and `lib::B`, the typedef `lib::X` is
    // `lib::R::inner`, `lib::B::inner` is `lib::P1`, `lib::P1::inner` is
    // `lib::P2` and `lib::P2::inner` is `lib::P1`. The bases of `lib::R`
    // need the target of `lib::X`, which needs the bases of `lib::R`. The
    // tagfile is read with the typedef before the records and after them.
    // The base `lib::X` names nothing while its own target is looked up, so
    // `lib::R` keeps the base `lib::B`, and the members of `lib::B`,
    // `lib::P1` and `lib::P2`, which no cycle reaches, link to their own
    // pages.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters,
    // twice; the test then makes a fixed number of lookups.
    void
    testNamesNamingEachOtherEnd()
    {
        std::string const root(base_);
        for (bool typedefsFirst: {false, true})
        {
            std::string text = "<tagfile>";
            text += typedefsFirst ? cycleTypedef_ : cycleRecords_;
            text += typedefsFirst ? cycleRecords_ : cycleTypedef_;
            text += "</tagfile>\n";
            Symbols s;
            s.insert(text);
            // Any answer will do, as long as the lookup ends
            std::string const which = s.url("lib::R::which");
            BOOST_TEST((which == "(not found)" ||
                which == root + "p1.html#which" ||
                which == root + "p2.html#which"));
            BOOST_TEST(s.url("lib::B::inner") == root + "b.html#inner");
            BOOST_TEST(s.url("lib::P1::which") == root + "p1.html#which");
            BOOST_TEST(s.url("lib::P2::which") == root + "p2.html#which");
        }
    }

    // The tagfile of a chain of names, one compound per element: the class
    // `::middle`, the namespace `lib` alone, `lib` with the typedef
    // `lib::alias`, and the class `lib::derived`. A test that inserts them
    // one at a time reads what the names find after each entry.
    static constexpr std::string_view chainCompounds_[] = {
        R"(<compound kind="class">
  <name>middle</name>
  <filename>middle.html</filename>
</compound>
)",
        R"(<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
</compound>
)",
        R"(<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>middle</type><name>alias</name>
    <anchorfile>lib.html</anchorfile><anchor>alias</anchor><arglist/>
  </member>
</compound>
)",
        R"(<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>lib::alias</base>
</compound>
)"};

    // An arrival changes what a chain of names finds: `lib::middle` arrives
    // after `lib::alias`, written `middle`, and `lib::derived`, which lists
    // the base `lib::alias`, since a second tagfile lists it. The test
    // inserts one compound at a time and checks the target and the base
    // after each, and checks them again in an index that reads the compounds
    // as two tagfiles.
    //
    // # Complexity
    //
    // Constant: the tagfiles have a fixed size.
    void
    testChainOfNames()
    {
        using Names = std::vector<std::string>;
        std::string_view const last = R"(<compound kind="class">
  <name>lib::middle</name>
  <filename>lib_middle.html</filename>
</compound>
)";
        // The names `lib::alias` and the base of `lib::derived` find
        auto const found = [](Symbols const& s)
        {
            TagfileLookup const v = s.view();
            std::vector<Node> nodes{v.target(detail::findByQualifiedName(s.index(), "lib::alias"))};
            for (Node const base:
                 v.bases(detail::findByQualifiedName(s.index(), "lib::derived")))
            {
                nodes.push_back(base);
            }
            Names names;
            for (Node const node: nodes)
            {
                names.push_back(node
                    ? TagfileIndexTestAccess::nameOf(s.index(), *node)
                    : std::string("(none)"));
            }
            return names;
        };
        auto const insert = [](Symbols& s, std::string_view const compounds)
        {
            s.insert("<tagfile>\n" + std::string(compounds) + "</tagfile>\n");
        };
        Symbols steps;
        insert(steps, chainCompounds_[0]);
        insert(steps, chainCompounds_[1]);
        BOOST_TEST((found(steps) == Names{"(none)"}));
        insert(steps, chainCompounds_[2]);
        BOOST_TEST((found(steps) == Names{"::middle"}));
        insert(steps, chainCompounds_[3]);
        BOOST_TEST((found(steps) == Names{"::middle", "::middle"}));
        insert(steps, last);
        BOOST_TEST((found(steps) == Names{"lib::middle", "lib::middle"}));

        Symbols whole;
        insert(whole, std::string(chainCompounds_[0]) +
            std::string(chainCompounds_[2]) + std::string(chainCompounds_[3]));
        BOOST_TEST((found(whole) == Names{"::middle", "::middle"}));
        insert(whole, last);
        BOOST_TEST((found(whole) == Names{"lib::middle", "lib::middle"}));
    }

    // The names of a cycle keep the same answers after an entry nothing
    // names arrives, and the names out of the cycle find their own class:
    // the records of `testNamesNamingEachOtherEnd` with the typedef inserted
    // last, where `lib::B::inner` is `lib::P1`, `lib::P1::inner` is
    // `lib::P2` and `lib::P2::inner` is `lib::P1` before and after the
    // typedef closes the cycle.
    //
    // # Complexity
    //
    // Constant: the tagfiles have a fixed size.
    void
    testCycleKeepsItsAnswers()
    {
        using Names = std::vector<std::string>;
        auto const nameOf = [](Symbols const& s, Node const node)
        {
            return node ? TagfileIndexTestAccess::nameOf(s.index(), *node)
                        : std::string("(none)");
        };
        // The written targets of the typedefs `inner`, before any is followed
        auto const inner = [&](Symbols const& s)
        {
            Names names;
            for (std::string const alias:
                 {"lib::B::inner", "lib::P1::inner", "lib::P2::inner"})
            {
                Node const node = detail::findByQualifiedName(s.index(), alias);
                names.push_back(nameOf(s, s.view().target(node)));
            }
            return names;
        };
        auto const bases = [&](Symbols const& s)
        {
            Names names;
            for (Node const base:
                 s.view().bases(detail::findByQualifiedName(s.index(), "lib::R")))
            {
                names.push_back(nameOf(s, base));
            }
            return names;
        };
        auto const target = [&](Symbols const& s)
        {
            return nameOf(s,
                s.view().target(detail::findByQualifiedName(s.index(), "lib::X")));
        };
        Symbols s;
        s.insert("<tagfile>" + std::string(cycleRecords_) + "</tagfile>\n");
        Names const unchanged{"lib::P1", "lib::P2", "lib::P1"};
        BOOST_TEST((inner(s) == unchanged));
        BOOST_TEST((bases(s) == Names{"lib::B"}));

        s.insert("<tagfile>" + std::string(cycleTypedef_) + "</tagfile>\n");
        BOOST_TEST((inner(s) == unchanged));
        Names const inCycle = bases(s);
        BOOST_TEST((!inCycle.empty() && inCycle.back() == "lib::B"));
        std::string const targetInCycle = target(s);
        BOOST_TEST(targetInCycle != "(none)");

        s.insert("<tagfile><compound kind=\"class\"><name>lib::Z</name>"
            "<filename>z.html</filename></compound></tagfile>\n");
        BOOST_TEST((inner(s) == unchanged));
        BOOST_TEST((bases(s) == inCycle));
        BOOST_TEST(target(s) == targetInCycle);
    }

    // The base `middle` of `lib::derived` names nothing until `lib::middle`
    // arrives, in the tagfile of the example of `TagfileIndex`: `lib` holds
    // the unscoped enumeration `lib::mode`, which a lookup of `middle` in
    // `lib` also searches.
    //
    // # Complexity
    //
    // Constant: the tagfile has a fixed size.
    void
    testPendingBase()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="enumeration">
    <name>mode</name>
    <anchorfile>lib.html</anchorfile><anchor>e2</anchor><arglist/>
  </member>
  <member kind="enumvalue">
    <name>slow</name>
    <anchorfile>lib.html</anchorfile><anchor>e2a1</anchor><arglist/>
  </member>
</compound>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>middle</base>
</compound>
</tagfile>
)");
        Node const derived = detail::findByQualifiedName(s.index(), "lib::derived");
        BOOST_TEST(s.view().bases(derived).empty());
        auto const written = s.index().bases(derived);
        BOOST_TEST(written.size() == 1);
        MRDOCS_CHECK_OR(written.size() == 1);
        BOOST_TEST(written.front().text == "middle");
        BOOST_TEST(!written.front().node);
        s.insert(R"(<tagfile>
<compound kind="class">
  <name>lib::middle</name>
  <filename>middle.html</filename>
</compound>
</tagfile>
)");
        std::vector<Node> const bases = s.view().bases(derived);
        BOOST_TEST(bases.size() == 1);
        MRDOCS_CHECK_OR(bases.size() == 1);
        BOOST_TEST((detail::findByQualifiedName(s.index(), "lib::middle") == bases.front()));
    }

    // Reading a signature of the index leaves it valid after the index
    // grows: `lib::f(int)` and `lib::box<int>` are read, a second tagfile
    // is inserted, and the parameter and the argument still read `int`.
    //
    // # Complexity
    //
    // Constant: the tagfiles have a fixed size.
    void
    testSignaturesOwnTheirParse()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>f</anchor>
    <arglist>(int x) const</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
</compound>
</tagfile>
)");
        detail::FunctionSignature const f =
            s.index().function(s.find("lib::f"));
        Node const boxInt = s.find("lib::box<int>");
        detail::TemplateSignature const box = s.index().templ(boxInt);
        BOOST_TEST(s.index().argumentsText(boxInt).find("int") !=
            std::string_view::npos);
        s.insert(manyClasses(100));
        BOOST_TEST(f.isFunction);
        BOOST_TEST(f.isConst);
        using Types = std::span<Polymorphic<Type> const>;
        Types const* const params = std::get_if<Types>(&f.params);
        BOOST_TEST((params && params->size() == 1));
        BOOST_TEST(box.present);
        BOOST_TEST(box.primary);
        BOOST_TEST(box.args.size() == 1);
        MRDOCS_CHECK_OR(params && params->size() == 1 && box.args.size() == 1);
        BOOST_TEST(toString(*params->front()) == "int");
        BOOST_TEST(toString(*box.args.front()) == "int");
    }

    // The specialization a reference picks is the one its arguments name,
    // whether the listed text is the same or not: each case below lists
    // specializations, and gives the page of references to them.
    //
    // # Complexity
    //
    // O(n) to read and index the fixtures of n characters; the test then
    // makes a fixed number of lookups.
    void
    testListedTextAndArgumentsPickTheSame()
    {
        std::string const root(base_);
        auto const record = [](
            std::string_view const name,
            std::string_view const page,
            std::string_view const params = {})
        {
            return "<compound kind=\"struct\"><name>lib::" + std::string(name) +
                "</name><filename>" + std::string(page) + "</filename>" +
                std::string(params) + "</compound>\n";
        };
        std::string const primary =
            record("box", "box.html", "<templarg>class T</templarg>");
        std::string const count =
            "<compound kind=\"namespace\"><name>lib</name>"
            "<filename>lib.html</filename><member kind=\"typedef\">"
            "<type>int</type><name>count</name>"
            "<anchorfile>lib.html</anchorfile><anchor>c</anchor><arglist/>"
            "</member></compound>\n";
        auto const read = [](std::string const& compounds)
        {
            Symbols s;
            s.insert("<tagfile>\n" + compounds + "</tagfile>\n");
            return s;
        };

        // An alias in the listed arguments
        Symbols const alias = read(
            primary + count + record("box&lt; count &gt;", "box_count.html"));
        BOOST_TEST(alias.url("lib::box<int>") == root + "box_count.html");
        BOOST_TEST(alias.url("lib::box<lib::count>") == root + "box_count.html");
        BOOST_TEST(alias.url("lib::box<long>") == root + "box.html");

        // A default argument left out, in the list or in the reference
        std::string const trait = record("trait", "trait.html",
            "<templarg>class T</templarg><templarg>class U = void</templarg>");
        for (std::string_view const listed:
             {"trait&lt; int &gt;", "trait&lt; int, void &gt;"})
        {
            Symbols const defaults = read(trait + record(listed, "ti.html"));
            BOOST_TEST(defaults.url("lib::trait<int>") == root + "ti.html");
            BOOST_TEST(defaults.url("lib::trait<int, void>") == root + "ti.html");
            BOOST_TEST(defaults.url("lib::trait<int, int>") == root + "trait.html");
        }

        // A partial specialization with a parameter named as a class: the
        // text `T *` of the pattern is not the class `lib::T`, and matches
        // every pointer
        Symbols const partial = read(
            primary + record("T", "t.html") +
            record("box&lt; T * &gt;", "box_ptr.html",
                "<templarg>class T</templarg>") +
            record("box&lt; char * &gt;", "box_char.html"));
        BOOST_TEST(partial.url("lib::box<int *>") == root + "box_ptr.html");
        BOOST_TEST(partial.url("lib::box<lib::T *>") == root + "box_ptr.html");
        BOOST_TEST(partial.url("lib::box<char *>") == root + "box_char.html");
        BOOST_TEST(partial.url("lib::box<char*>") == root + "box_char.html");
        BOOST_TEST(partial.url("lib::box<lib::T>") == root + "box.html");

        // The same specialization listed twice, under two texts: the one
        // with the text of the argument is picked, wherever it is listed
        std::string const byAlias =
            record("box&lt; count &gt;", "box_count.html");
        std::string const byType = record("box&lt; int &gt;", "box_int.html");
        for (bool const aliasFirst: {true, false})
        {
            Symbols const twice = read(primary + count +
                (aliasFirst ? byAlias + byType : byType + byAlias));
            BOOST_TEST(twice.url("lib::box<int>") == root + "box_int.html");
            BOOST_TEST(twice.url("lib::box<lib::count>") == root + "box_int.html");
        }

        // A name written without its scope, in the list and in the
        // reference, is read from the scope of the template: `widget` is
        // the class `lib::widget`, which hides `::widget`
        Symbols const names = read(
            primary + record("widget", "lib_widget.html") +
            "<compound kind=\"struct\"><name>widget</name>"
            "<filename>widget.html</filename></compound>\n"
            "<compound kind=\"struct\"><name>other::widget</name>"
            "<filename>other_widget.html</filename></compound>\n" +
            record("box&lt; widget &gt;", "box_widget.html"));
        BOOST_TEST(names.url("lib::box<lib::widget>") == root + "box_widget.html");
        BOOST_TEST(names.url("lib::box<widget>") == root + "box_widget.html");
        BOOST_TEST(names.url("lib::box<other::widget>") == root + "box.html");
    }

    // The same `<templarg>` text parses into another parameter once a later
    // tagfile lists a concept: `lib::box` writes `<templarg>integral_like
    // V</templarg>`, where `integral_like` names the typedef
    // `::integral_like`, so `V` is not constrained. A second tagfile lists
    // the concept `lib::integral_like`, which is closer to `lib::box`, so
    // `V` is constrained. The text the index keeps is the same before and
    // after.
    //
    // # Complexity
    //
    // Constant: the tagfiles have a fixed size.
    void
    testConceptChangesParsedParameter()
    {
        detail::tagfile::TagfileIndex index;
        BOOST_TEST(index.insert(R"(<tagfile>
<compound kind="file">
  <name>types.hpp</name>
  <filename>types_8hpp.html</filename>
  <member kind="typedef">
    <type>int</type><name>integral_like</name>
    <anchorfile>types_8hpp.html</anchorfile><anchor>il</anchor><arglist/>
  </member>
</compound>
<compound kind="class">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>integral_like V</templarg>
</compound>
</tagfile>
)", base_).has_value());
        Optional<detail::tagfile::EntryIndex> const box =
            detail::findByQualifiedName(index, "lib::box");
        auto const show = [&]
        {
            detail::TemplateSignature const t = index.templ(box);
            std::string text;
            for (std::string_view const param:
                 TagfileIndexTestAccess::templateParameterTexts(index, *box))
            {
                text += "text " + std::string(param);
            }
            text += t.constrained ? ", constrained" : ", unconstrained";
            for (Polymorphic<TParam> const& param: t.params)
            {
                text += param->isType() ? ", type" : ", non-type";
                text += " " + param->Name;
            }
            return text;
        };
        BOOST_TEST(show() == "text integral_like V, unconstrained, type V");
        BOOST_TEST(index.insert(R"(<tagfile>
<compound kind="concept">
  <name>lib::integral_like</name>
  <filename>integral_like.html</filename>
</compound>
</tagfile>
)", base_).has_value());
        BOOST_TEST(show() == "text integral_like V, constrained, type V");
    }

    // The tagfile text of classes in one namespace, the second half of them
    // derived from the first half: with 8 classes, `lib::c3` derives from
    // no class and `lib::c7` from `lib::c3`, and every class lists its
    // member `m<i>()` at `c<i>.html`. `timeResolvingManyBases` reads it to
    // time the lookup of a member through a base.
    //
    // # Complexity
    //
    // O(c) to write the text of c classes.
    static
    std::string
    manyBases(int const classes)
    {
        int const derived = classes / 2;
        std::string contents = "<tagfile>\n";
        for (int i = 0; i < classes; ++i)
        {
            std::string const name = "c" + std::to_string(i);
            contents += "<compound kind=\"class\"><name>lib::" + name +
                "</name><filename>" + name + ".html</filename>";
            if (i >= derived)
            {
                contents += "<base>lib::c" + std::to_string(i - derived) +
                    "</base>";
            }
            contents += "<member kind=\"function\"><type>void</type><name>m" +
                std::to_string(i) + "</name><anchorfile>" + name +
                ".html</anchorfile><anchor>m</anchor><arglist>()</arglist>"
                "</member></compound>\n";
        }
        contents += "</tagfile>\n";
        return contents;
    }

    // The best of a few runs of the resolution of `classes` classes, in
    // microseconds of processor time, without the time to read the tagfile:
    // each run reads the fixture, starts the clock, looks up the member
    // `m<i - classes/2>` of `lib::c<i>` for the second half of the classes,
    // and stops it.
    long long
    timeResolvingManyBases(int const classes)
    {
        std::string const contents = manyBases(classes);
        long long best = std::numeric_limits<long long>::max();
        for (int run = 0; run < 3; ++run)
        {
            Symbols symbols;
            symbols.insert(contents);
            symbols.index();
            std::clock_t const start = std::clock();
            for (int i = classes / 2; i < classes; ++i)
            {
                // The member of the base that the class inherits
                Node const found = symbols.find("lib::c" + std::to_string(i) +
                    "::m" + std::to_string(i - classes / 2));
                BOOST_TEST(found);
            }
            long long const elapsed = microsecondsSince(start);
            best = std::min(best, elapsed);
        }
        return best;
    }

    // Resolving the bases of many classes takes linear time.
    //
    // A lookup resolves only the bases of the classes on its way. Four
    // times the classes must take less than eight times as long, where a
    // quadratic resolution takes about sixteen.
    void
    testManyBasesResolveInLinearTime()
    {
        long long const small = timeResolvingManyBases(2000);
        long long const large = timeResolvingManyBases(8000);
        BOOST_TEST(large < 8 * std::max<long long>(small, 1000));
    }

    // The tagfile text of `count` explicit specializations of one class
    // template, the second half of them derived from specializations of the
    // first half: with 4, `lib::trait<lib::C2>` derives from
    // `lib::trait<lib::C0>`, and `lib::trait` alone is a template with the
    // parameters `class T` and `class U = void`.
    // `around` is the scope each argument is written with: with an empty
    // one, the specialization is listed as `lib::trait< C2 >`.
    // `timePickingSpecializations` reads it to time picking a
    // specialization by its arguments, and
    // `timeIndexingManySpecializations` to time indexing them.
    //
    // # Complexity
    //
    // O(c) to write the text of c specializations.
    static
    std::string
    manySpecializations(int const count, std::string const& around = "lib::")
    {
        std::string contents =
            "<tagfile>\n"
            "<compound kind=\"struct\"><name>lib::trait</name>"
            "<filename>trait.html</filename><templarg>class T</templarg>"
            "<templarg>class U = void</templarg></compound>\n";
        for (int i = 0; i < count; ++i)
        {
            std::string const name = "C" + std::to_string(i);
            contents += "<compound kind=\"struct\"><name>lib::" + name +
                "</name><filename>" + name + ".html</filename></compound>\n";
        }
        for (int i = 0; i < count; ++i)
        {
            std::string const id = std::to_string(i);
            contents += "<compound kind=\"struct\"><name>lib::trait&lt; " +
                around + "C" + id + " &gt;</name><filename>t" + id +
                ".html</filename>";
            if (i >= count / 2)
            {
                contents += "<base>trait&lt; " + around + "C" +
                    std::to_string(i - count / 2) + " &gt;</base>";
            }
            contents += "<member kind=\"function\"><type>void</type><name>m" +
                id + "</name><anchorfile>t" + id +
                ".html</anchorfile><anchor>m</anchor><arglist>()</arglist>"
                "</member></compound>\n";
        }
        contents += "</tagfile>\n";
        return contents;
    }

    // The best of a few runs of 200 picks among `count` specializations, in
    // microseconds of processor time, without the time to read the tagfile:
    // each pick resolves `lib::trait<lib::C<i>>` for one of the last
    // specializations, in a lookup of its own.
    // `around` is the scope the tagfile writes in the arguments, and
    // `declarator` follows the class in the reference: with `*`, the pick of
    // `lib::trait<lib::C<i>*>` is the template.
    long long
    timePickingSpecializations(
        int const count,
        std::string const& around = "lib::",
        std::string const& declarator = "")
    {
        std::string const contents = manySpecializations(count, around);
        long long best = std::numeric_limits<long long>::max();
        for (int run = 0; run < 3; ++run)
        {
            Symbols symbols;
            symbols.insert(contents);
            std::clock_t const start = std::clock();
            for (int i = count - 200; i < count; ++i)
            {
                // The specialization a base names
                TagfileLookup const view = symbols.view();
                Node const found = view.resolveType(view.global(),
                    "lib::trait<lib::C" + std::to_string(i) + declarator + ">");
                BOOST_TEST(found);
            }
            long long const elapsed = microsecondsSince(start);
            best = std::min(best, elapsed);
        }
        return best;
    }

    // Picking a specialization takes time linear in their number.
    //
    // The pick compares the text of each and parses only the one it finds.
    // Four times the specializations must take less than eight times as
    // long.
    void
    testManySpecializationsResolveInLinearTime()
    {
        long long const small = timePickingSpecializations(1000);
        long long const large = timePickingSpecializations(4000);
        BOOST_TEST(large < 8 * std::max<long long>(small, 2000));
    }

    // `lib::trait<lib::C999>` finds the entry of `lib::trait< lib::C999 >`,
    // or of `lib::trait< C999 >` as Doxygen lists a declaration inside the
    // namespace, by the text, without the default argument `void` that
    // neither writes. `lib::trait<lib::C999*>` has the text of no entry, so
    // it parses the 1000 specializations, which takes more than ten times
    // as long.
    //
    // # Complexity
    //
    // O(c) over the three runs of c = 1000 specializations.
    void
    testListedArgumentsAreFoundByText()
    {
        long long const qualified = timePickingSpecializations(1000);
        long long const unqualified = timePickingSpecializations(1000, "");
        long long const unlisted =
            timePickingSpecializations(1000, "lib::", "*");
        BOOST_TEST(3 * qualified < unlisted);
        BOOST_TEST(3 * unqualified < unlisted);
    }

    // The best of a few runs of indexing the fixture of `count`
    // specializations that name each other, in microseconds of processor time:
    // each run starts the clock, adds the text to a new index, and stops the
    // clock. The insertion of every specialization places it among the members
    // of `lib`.
    long long
    timeIndexingManySpecializations(int const count)
    {
        std::string const contents = manySpecializations(count);
        long long best = std::numeric_limits<long long>::max();
        for (int run = 0; run < 3; ++run)
        {
            detail::tagfile::TagfileIndex index;
            std::clock_t const start = std::clock();
            BOOST_TEST(index.insert(contents, base_).has_value());
            long long const elapsed = microsecondsSince(start);
            BOOST_TEST(index.size() > static_cast<std::size_t>(count));
            best = std::min(best, elapsed);
        }
        return best;
    }

    // Indexing a template with many specializations takes linear time.
    //
    // Each keeps its arguments as text, with no parse of the ones already
    // listed. Four times the specializations must take less than eight
    // times as long.
    void
    testManySpecializationsIndexInLinearTime()
    {
        long long const small = timeIndexingManySpecializations(1000);
        long long const large = timeIndexingManySpecializations(4000);
        BOOST_TEST(large < 8 * std::max<long long>(small, 2000));
    }

    // A base written with arguments finds its specialization when the
    // tagfiles list only specializations of the template, with no primary:
    // `lib::D` lists the base `lib::trait<int>`, and the tagfile lists
    // `lib::trait<lib::C0>` and `lib::trait<int>`, `lib::D` before them and
    // after them. `lib::D::mi` finds the member of `lib::trait<int>` in both
    // orders.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters,
    // twice; the test then makes a fixed number of lookups.
    void
    testOnlySpecializationsListed()
    {
        std::string_view const derived = R"(
<compound kind="struct">
  <name>lib::D</name>
  <filename>d.html</filename>
  <base>lib::trait&lt; int &gt;</base>
</compound>
)";
        std::string_view const specializations = R"(
<compound kind="struct">
  <name>lib::C0</name>
  <filename>c0.html</filename>
</compound>
<compound kind="struct">
  <name>lib::trait&lt; lib::C0 &gt;</name>
  <filename>tc0.html</filename>
  <member kind="function">
    <type>void</type><name>m0</name>
    <anchorfile>tc0.html</anchorfile><anchor>m0</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::trait&lt; int &gt;</name>
  <filename>ti.html</filename>
  <member kind="function">
    <type>void</type><name>mi</name>
    <anchorfile>ti.html</anchorfile><anchor>mi</anchor>
    <arglist>()</arglist>
  </member>
</compound>
)";
        std::string const root(base_);
        for (bool derivedFirst: {true, false})
        {
            std::string text = "<tagfile>";
            text += derivedFirst ? derived : specializations;
            text += derivedFirst ? specializations : derived;
            text += "</tagfile>\n";
            Symbols s;
            s.insert(text);
            BOOST_TEST(s.url("lib::D::mi") == root + "ti.html#mi");
            BOOST_TEST(s.url("lib::D::m0") == "(not found)");
            BOOST_TEST(s.url("lib::trait<lib::C0>::m0") == root + "tc0.html#m0");
        }
    }

    // A later tagfile ends a cycle of names: the first tagfile is the cycle
    // of `testNamesNamingEachOtherEnd`, where the bases of `lib::R` and the
    // target of the typedef `lib::X`, written `lib::R::inner`, need each
    // other, and `lib::R` also lists first the base `lib::BB`, a typedef of
    // `lib::K`, which no tagfile lists yet. The second tagfile lists
    // `lib::K`, with the member typedef `inner` naming `lib::Q`, so the
    // bases of `lib::R` start with `lib::K` and the target of `lib::X` is
    // `lib::Q`, which ends the cycle: `lib::X::which` and `lib::R::which`
    // find the member of `lib::Q`. A lookup before the second tagfile ends
    // too, and leaves nothing behind that changes the later ones.
    //
    // # Complexity
    //
    // O(n) to read and index the two fixtures of n characters;
    // the test then makes a fixed number of lookups.
    void
    testLaterTagfileEndsACycle()
    {
        std::string_view const first = R"(<tagfile>
<compound kind="class">
  <name>lib::R</name>
  <filename>r.html</filename>
  <base>lib::BB</base>
  <base>lib::X</base>
  <base>lib::B</base>
</compound>
<compound kind="class">
  <name>lib::B</name>
  <filename>b.html</filename>
  <member kind="typedef">
    <type>lib::P1</type><name>inner</name>
    <anchorfile>b.html</anchorfile><anchor>inner</anchor><arglist/>
  </member>
</compound>
<compound kind="class">
  <name>lib::P1</name>
  <filename>p1.html</filename>
  <member kind="typedef">
    <type>lib::P2</type><name>inner</name>
    <anchorfile>p1.html</anchorfile><anchor>inner</anchor><arglist/>
  </member>
  <member kind="function">
    <type>void</type><name>which</name>
    <anchorfile>p1.html</anchorfile><anchor>which</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::P2</name>
  <filename>p2.html</filename>
  <member kind="typedef">
    <type>lib::P1</type><name>inner</name>
    <anchorfile>p2.html</anchorfile><anchor>inner</anchor><arglist/>
  </member>
  <member kind="function">
    <type>void</type><name>which</name>
    <anchorfile>p2.html</anchorfile><anchor>which</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>lib::R::inner</type><name>X</name>
    <anchorfile>lib.html</anchorfile><anchor>x</anchor><arglist/>
  </member>
  <member kind="typedef">
    <type>lib::K</type><name>BB</name>
    <anchorfile>lib.html</anchorfile><anchor>bb</anchor><arglist/>
  </member>
</compound>
</tagfile>
)";
        std::string_view const second = R"(<tagfile>
<compound kind="class">
  <name>lib::K</name>
  <filename>k.html</filename>
  <member kind="typedef">
    <type>lib::Q</type><name>inner</name>
    <anchorfile>k.html</anchorfile><anchor>inner</anchor><arglist/>
  </member>
</compound>
<compound kind="class">
  <name>lib::Q</name>
  <filename>q.html</filename>
  <member kind="function">
    <type>void</type><name>which</name>
    <anchorfile>q.html</anchorfile><anchor>which</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)";
        std::string const root(base_);
        Symbols s;
        s.insert(first);
        std::string const inCycle = s.url("lib::R::which");
        BOOST_TEST((inCycle == "(not found)" ||
            inCycle == root + "p1.html#which" ||
            inCycle == root + "p2.html#which"));
        s.insert(second);
        BOOST_TEST(s.url("lib::X::which") == root + "q.html#which");
        BOOST_TEST(s.url("lib::R::which") == root + "q.html#which");
    }

    // A base URL is cleaned up as text: no `.` segment, a `..` collapses
    // unless it leads a relative base URL, a relative one that does not
    // climb out starts with `./`, and it ends with one `/`: for example,
    // `normalizeBaseUrl("sub/../x")` is `./x/` and `normalizeBaseUrl("")`
    // is `./`. A base URL with a query or a fragment is left as it is, and
    // the index encodes the braces and spaces of the path when it resolves
    // a reference against one, so the base `../{odd} docs` gives
    // `../%7Bodd%7D%20docs/b.html`.
    //
    // # Complexity
    //
    // O(L) to normalize each of the fixed number of base URLs
    // of L characters, and the fixed number of lookups.
    void
    testBaseUrlsAreNormalized()
    {
        using detail::tagfile::normalizeBaseUrl;
        BOOST_TEST(normalizeBaseUrl("") == "./");
        BOOST_TEST(normalizeBaseUrl("../other/html") == "../other/html/");
        BOOST_TEST(normalizeBaseUrl("sub") == "./sub/");
        BOOST_TEST(normalizeBaseUrl("html/ext") == "./html/ext/");
        BOOST_TEST(normalizeBaseUrl("../../a/../b/") == "../../b/");
        BOOST_TEST(normalizeBaseUrl("sub/../x") == "./x/");
        BOOST_TEST(normalizeBaseUrl("sub/./x//y") == "./sub/x//y/");
        BOOST_TEST(normalizeBaseUrl("https://h/a//b") == "https://h/a//b/");
        BOOST_TEST(normalizeBaseUrl("https://h/a//../b") == "https://h/a/b/");
        BOOST_TEST(normalizeBaseUrl("https://h/a/") == "https://h/a/");
        BOOST_TEST(normalizeBaseUrl("https://h/a") == "https://h/a/");
        BOOST_TEST(normalizeBaseUrl(".//../y") == "./y/");
        BOOST_TEST(normalizeBaseUrl("/a/..//b") == "/.//b/");
        BOOST_TEST(normalizeBaseUrl("/.//b/") == "/.//b/");
        BOOST_TEST(normalizeBaseUrl("a/..//b") == ".//b/");
        BOOST_TEST(
            normalizeBaseUrl("//cdn.example/geom") == "//cdn.example/geom/");
        BOOST_TEST(
            normalizeBaseUrl("//cdn.example/a/../b") == "//cdn.example/b/");
        BOOST_TEST(normalizeBaseUrl("//cdn.example") == "//cdn.example/");
        BOOST_TEST(normalizeBaseUrl("./sub") == "./sub/");
        BOOST_TEST(normalizeBaseUrl("sub/..") == "./");
        BOOST_TEST(normalizeBaseUrl("/libs/geom") == "/libs/geom/");
        BOOST_TEST(normalizeBaseUrl("/libs/./geom/../x/") == "/libs/x/");
        BOOST_TEST(normalizeBaseUrl("/../x/") == "/x/");
        BOOST_TEST(normalizeBaseUrl("/") == "/");
        BOOST_TEST(normalizeBaseUrl("https://h/a/../b") == "https://h/b/");
        BOOST_TEST(normalizeBaseUrl("https://h/../b/") == "https://h/b/");
        BOOST_TEST(normalizeBaseUrl("https://h") == "https://h/");
        BOOST_TEST(normalizeBaseUrl("https://h/a/../b?x#y") ==
                   "https://h/a/../b?x#y");

        // The base URLs a relative reference is resolved against, as the
        // index gives them
        auto const url = [](std::string_view baseUrl)
        {
            Symbols symbols;
            symbols.insert(
                "<tagfile><compound kind=\"struct\"><name>a::b</name>"
                "<filename>b.html</filename></compound></tagfile>",
                baseUrl);
            return tagfileUrl(symbols.index(), "a::b");
        };
        BOOST_TEST(url("../x/./y") == "../x/y/b.html");
        BOOST_TEST(url("/libs/../geom") == "/geom/b.html");
        BOOST_TEST(url("") == "./b.html");
        BOOST_TEST(url("//cdn.example/geom") == "//cdn.example/geom/b.html");
        BOOST_TEST(url("../{odd} docs") == "../%7Bodd%7D%20docs/b.html");
    }

    // A tagfile of many classes: each of `count` classes is `big::C<i>` at
    // `big/C<i>.html`, with four members `m<j>()` that take
    // `(int, std::string const&)`.
    //
    // # Complexity
    //
    // O(c) to write the text of c classes.
    static
    std::string
    manyClasses(std::size_t const count)
    {
        std::string text = "<?xml version=\"1.0\"?>\n<tagfile>\n";
        for (std::size_t i = 0; i < count; ++i)
        {
            std::string const name = "C" + std::to_string(i);
            text += "<compound kind=\"class\"><name>big::" + name +
                "</name><filename>big/" + name + ".html</filename>\n";
            for (int j = 0; j < 4; ++j)
            {
                text += "  <member kind=\"function\"><type>void</type><name>m" +
                    std::to_string(j) + "</name><anchorfile>big/" + name +
                    "/m" + std::to_string(j) + ".html</anchorfile>"
                    "<anchor></anchor><arglist>(int, std::string const&amp;)"
                    "</arglist></member>\n";
            }
            text += "</compound>\n";
        }
        text += "</tagfile>\n";
        return text;
    }

    // The authority of a scheme URL is not encoded, its path is. For example,
    // the space in `https://[2001:db8::1]/docs/a b` becomes `%20`
    // and the address keeps its brackets and colons, `../{odd} docs/`
    // becomes `../%7Bodd%7D%20docs/`, and a reference against the base
    // `https://[2001:db8::1]/docs` keeps the authority and gets `b.html`.
    //
    // # Complexity
    //
    // O(L) to encode each of the fixed number of strings of L
    // characters; the lookup after them is of a fixed cost.
    void
    testAuthorityIsNotEncoded()
    {
        using detail::tagfile::withDelimitersEncoded;
        BOOST_TEST(withDelimitersEncoded("https://[2001:db8::1]/docs/a b") ==
            "https://[2001:db8::1]/docs/a%20b");
        BOOST_TEST(withDelimitersEncoded("https://[2001:db8::1]") ==
            "https://[2001:db8::1]");
        BOOST_TEST(withDelimitersEncoded("../{odd} docs/") ==
            "../%7Bodd%7D%20docs/");
        BOOST_TEST(withDelimitersEncoded("a\nb\rc\td") == "a%0Ab%0Dc%09d");
        BOOST_TEST(withDelimitersEncoded("//[2001:db8::1]/a b") ==
            "//[2001:db8::1]/a%20b");
        Symbols s;
        s.insert(
            "<tagfile><compound kind=\"struct\"><name>a::b</name>"
            "<filename>b.html</filename></compound></tagfile>",
            "https://[2001:db8::1]/docs");
        BOOST_TEST(s.url("a::b") == "https://[2001:db8::1]/docs/b.html");
    }

    // One insertion of a tagfile inserts each entry it lists, in the order
    // the tagfile writes them: the namespace `lib`, its typedef
    // `lib::handle` and the class `lib::widget` are the entries 1, 2 and 3.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters.
    void
    testInsertAddsEachEntry()
    {
        using detail::tagfile::EntryIndex;
        std::string_view const tagfile = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>int</type><name>handle</name>
    <anchorfile>lib.html</anchorfile><anchor>handle</anchor>
  </member>
</compound>
<compound kind="class">
  <name>lib::widget</name>
  <filename>widget.html</filename>
</compound>
</tagfile>)";
        detail::tagfile::TagfileIndex index;
        Expected<void> const added = index.insert(tagfile, "https://a.example/");
        BOOST_TEST(added.has_value());
        BOOST_TEST(index.size() == 3);
        using Access = detail::tagfile::TagfileIndexTestAccess;
        BOOST_TEST(Access::nameOf(index, EntryIndex{1}) == "lib");
        BOOST_TEST(Access::nameOf(index, EntryIndex{2}) == "lib::handle");
        BOOST_TEST(Access::nameOf(index, EntryIndex{3}) == "lib::widget");
        BOOST_TEST(tagfileUrl(index, "lib::handle") ==
            "https://a.example/lib.html#handle");
        BOOST_TEST(tagfileUrl(index, "lib::widget") ==
            "https://a.example/widget.html");
    }

    // Only whitespace and comments may follow the root element: `<tagfile/>`
    // with a comment after it is accepted, and a second `<tagfile/>`, `junk`
    // or a `<compound/>` after it is not. Each text is read both as a
    // string and from a file, and both readers agree.
    //
    // # Complexity
    //
    // O(n) to read each of the fixed number of texts of n
    // characters, twice.
    void
    testTrailingContent()
    {
        auto const accepted = [&](std::string_view const text)
        {
            detail::tagfile::TagfileIndex fromText;
            bool const ok = fromText.insert(text, base_).has_value();
            // A file of this process alone, so two runs of the tests can
            // share the temporary directory
            ScopedTempFile const file("mrdocs-tagfile-trailing-test", "xml");
            BOOST_TEST(file);
            std::string const path(file.path());
            {
                std::ofstream out(path, std::ios::binary);
                out << text;
            }
            detail::tagfile::TagfileIndex fromFile;
            bool const fileOk = fromFile.insertFile(path, base_).has_value();
            BOOST_TEST(ok == fileOk);
            return ok && fileOk;
        };
        BOOST_TEST(accepted("<tagfile/>"));
        BOOST_TEST(accepted("<tagfile/>\n<!-- done -->\n"));
        BOOST_TEST(accepted("<tagfile></tagfile>  \n"));
        BOOST_TEST(accepted("<tagfile></tagfile><!-- a --> <!-- b -->"));
        BOOST_TEST(!accepted("<tagfile/><tagfile/>"));
        BOOST_TEST(!accepted("<tagfile/>junk"));
        BOOST_TEST(!accepted("<tagfile></tagfile><compound/>"));
        BOOST_TEST(!accepted("<tagfile></tagfile>\n<tagfile></tagfile>"));
        BOOST_TEST(!accepted("<tagfile></tagfile>text"));
    }

    // A file gives the index its text gives, also when it starts with a UTF-8
    // byte order mark: `a::b` resolves to the same URL whether the tagfile is
    // read from the file or from the string. A file that does not exist is an
    // error that names it.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters, once from the file
    // and once from the string.
    void
    testInsertFile()
    {
        std::string_view const text =
            "<tagfile><compound kind=\"struct\"><name>a::b</name>"
            "<filename>b.html</filename></compound></tagfile>";
        ScopedTempFile const file("mrdocs-tagfile-index-test", "xml");
        BOOST_TEST(file);
        std::string const path(file.path());
        {
            std::ofstream out(path, std::ios::binary);
            out << "\xEF\xBB\xBF" << text;
        }
        detail::tagfile::TagfileIndex fromFile;
        BOOST_TEST(fromFile.insertFile(path, base_).has_value());
        detail::tagfile::TagfileIndex fromText;
        BOOST_TEST(fromText.insert(text, base_).has_value());
        BOOST_TEST(fromFile.size() == fromText.size());
        BOOST_TEST(tagfileUrl(fromFile, "a::b").has_value());
        BOOST_TEST(
            tagfileUrl(fromFile, "a::b") == tagfileUrl(fromText, "a::b"));

        detail::tagfile::TagfileIndex missing;
        Expected<void> const failed = missing.insertFile(
            "no-such-tagfile.tag.xml", base_);
        BOOST_TEST(!failed.has_value());
        BOOST_TEST(failed.error().reason().find("no-such-tagfile.tag.xml") !=
            std::string::npos);
    }

    // `loadTagfiles` reads the tagfiles of a configuration in order: when two
    // of them list `a::b`, the page of the first one wins, and a name only
    // the second one lists has its page too. A tagfile that does not exist
    // is an error that names it. Addons without the cppreference tagfile
    // give a warning, unless `use-cppreference-tagfile` is off.
    //
    // # Complexity
    //
    // O(n) to read tagfiles of n characters.
    void
    testLoadTagfiles()
    {
        ScopedTempFile const first("mrdocs-load-tagfiles-1", "xml");
        ScopedTempFile const second("mrdocs-load-tagfiles-2", "xml");
        BOOST_TEST(first);
        BOOST_TEST(second);
        std::ofstream(std::string(first.path()), std::ios::binary) <<
            "<tagfile><compound kind=\"struct\"><name>a::b</name>"
            "<filename>b.html</filename></compound></tagfile>";
        std::ofstream(std::string(second.path()), std::ios::binary) <<
            "<tagfile><compound kind=\"struct\"><name>a::b</name>"
            "<filename>b.html</filename></compound>"
            "<compound kind=\"struct\"><name>a::c</name>"
            "<filename>c.html</filename></compound></tagfile>";

        report::Reporter reporter;
        reporter.setMinimumLevel(report::Level::fatal);
        Config config;
        config.useCppreferenceTagfile = false;
        config.inputTagfiles = {
            {std::string(first.path()), "https://first.example/"},
            {std::string(second.path()), "https://second.example/"}};
        Expected<detail::tagfile::TagfileIndex> const index = detail::tagfile::loadTagfiles(config, reporter);
        BOOST_TEST(index.has_value());
        if (index)
        {
            BOOST_TEST(tagfileUrl(*index, "a::b") == "https://first.example/b.html");
            BOOST_TEST(tagfileUrl(*index, "a::c") == "https://second.example/c.html");
        }
        BOOST_TEST(reporter.results().warnCount == 0);

        config.addons = "no-such-addons";
        config.useCppreferenceTagfile = true;
        BOOST_TEST(detail::tagfile::loadTagfiles(config, reporter).has_value());
        BOOST_TEST(reporter.results().warnCount == 1);

        config.inputTagfiles.push_back(
            {"no-such-tagfile.tag.xml", "https://third.example/"});
        Expected<detail::tagfile::TagfileIndex> const failed = detail::tagfile::loadTagfiles(config, reporter);
        BOOST_TEST(!failed.has_value());
        if (!failed)
        {
            BOOST_TEST(failed.error().reason().find("no-such-tagfile.tag.xml") !=
                std::string::npos);
        }
    }

    // A `&` that starts no reference is an error that says so and names its
    // line, without quoting the text up to a later `;`: for example,
    // `<name>a & b</name>`. A reference nothing defines and one the file
    // ends inside keep their own messages.
    //
    // # Complexity
    //
    // O(n) in the length n of each of the fixed number of fixtures.
    void
    testStrayAmpersandIsRejected()
    {
        auto const reason = [](std::string_view name)
        {
            detail::tagfile::TagfileIndex index;
            std::string const text =
                "<tagfile>\n<compound kind=\"class\"><name>" +
                std::string(name);
            Expected<void> const added = index.insert(text, base_);
            return added.has_value()
                ? std::string() : added.error().reason();
        };
        std::string const stray =
            "a \"&\" that starts no entity reference on line 2 of a tagfile";
        BOOST_TEST(reason("a & b</name>; x") == stray);
        BOOST_TEST(reason("a&&amp;</name>") == stray);
        BOOST_TEST(reason("a&;</name>") == stray);
        BOOST_TEST(reason("a&amp</name>;") == stray);
        BOOST_TEST(reason("&bogus;</name>").starts_with(
            "the entity reference \"&bogus;\" on line 2"));
        BOOST_TEST(reason("&#xZZ;</name>").starts_with(
            "the character reference \"&#xZZ;\" on line 2"));
        std::string const unterminated =
            "an unterminated entity reference on line 2 of a tagfile";
        BOOST_TEST(reason("a&") == unterminated);
        BOOST_TEST(reason("a&am") == unterminated);
    }

    // A member function template of a class picked by its arguments is the
    // member of that class, not of another that lists the same name:
    // `lib::mb<long>::mf<int>` gets the member of the primary at
    // `mb.html#pmf`, `lib::mb<int*>::mf<int>` the member of the partial
    // `lib::mb<T*>` at `mb_ptr.html#qmf`, and `lib::mb<char>::mf<int>` the
    // member of the explicit specialization at `mb_char.html#cmf`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testFunctionTemplateOfPickedClass()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::mb</name>
  <filename>mb.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>mf</name>
    <anchorfile>mb.html</anchorfile><anchor>pmf</anchor>
    <arglist>(U x)</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::mb&lt; T * &gt;</name>
  <filename>mb_ptr.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>mf</name>
    <anchorfile>mb_ptr.html</anchorfile><anchor>qmf</anchor>
    <arglist>(U x)</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::mb&lt; char &gt;</name>
  <filename>mb_char.html</filename>
  <member kind="function">
    <type>void</type><name>mf</name>
    <anchorfile>mb_char.html</anchorfile><anchor>cmf</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::mb<long>::mf<int>") == root + "mb.html#pmf");
        BOOST_TEST(s.url("lib::mb<long>::mf<int>(int)") ==
            root + "mb.html#pmf");
        BOOST_TEST(s.url("lib::mb<int*>::mf<int>") ==
            root + "mb_ptr.html#qmf");
        BOOST_TEST(s.url("lib::mb<char>::mf<int>") ==
            root + "mb_char.html#cmf");
    }

    // An argument written through an alias that the tagfile lists is the
    // type the alias names, so it picks the specialization with that type:
    // `lib::str` is a typedef of `std::string` and `lib::name` a typedef of
    // `str`, so `lib::box<lib::str>::inner` and `lib::box<lib::name>::inner`
    // get `box_str_inner.html`, as `lib::box<std::string>::inner` does,
    // while `lib::box<lib::str const&>::inner`, a reference and not the
    // aliased type, and `lib::box<int>::inner` get `box_inner.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testAliasArgumentsPickSpecializations()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class>lib::box::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>box_inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; std::string &gt;</name>
  <filename>box_str.html</filename>
  <class>lib::box&lt; std::string &gt;::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box&lt; std::string &gt;::inner</name>
  <filename>box_str_inner.html</filename>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>std::string</type><name>str</name>
    <anchorfile>lib.html</anchorfile><anchor>str</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>str</type><name>name</name>
    <anchorfile>lib.html</anchorfile><anchor>name</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::box<std::string>::inner") ==
            root + "box_str_inner.html");
        BOOST_TEST(s.url("lib::box<lib::str>::inner") ==
            root + "box_str_inner.html");
        BOOST_TEST(s.url("lib::box<lib::name>::inner") ==
            root + "box_str_inner.html");
        BOOST_TEST(s.url("lib::box<lib::str const&>::inner") ==
            root + "box_inner.html");
        BOOST_TEST(s.url("lib::box<int>::inner") == root + "box_inner.html");
    }

    // An alias for a const type keeps the const, so it picks the
    // specialization for const types and not the one for the bare type:
    // `lib::cint` is a typedef of `const int`, so `lib::box<lib::cint>::inner`
    // and `lib::box<lib::cint const>::inner` get `box_const_inner.html`, as
    // `lib::box<int const>::inner` does, while `lib::box<lib::iint>::inner`
    // and `lib::box<int>::inner` get `box_int_inner.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testAliasOfConstType()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
  <class>lib::box::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box::inner</name>
  <filename>box_inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
  <class>lib::box&lt; int &gt;::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box&lt; int &gt;::inner</name>
  <filename>box_int_inner.html</filename>
</compound>
<compound kind="struct">
  <name>lib::box&lt; T const &gt;</name>
  <filename>box_const.html</filename>
  <templarg>class T</templarg>
  <class>lib::box&lt; T const &gt;::inner</class>
</compound>
<compound kind="struct">
  <name>lib::box&lt; T const &gt;::inner</name>
  <filename>box_const_inner.html</filename>
</compound>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="typedef">
    <type>const int</type><name>cint</name>
    <anchorfile>lib.html</anchorfile><anchor>cint</anchor>
    <arglist></arglist>
  </member>
  <member kind="typedef">
    <type>int</type><name>iint</name>
    <anchorfile>lib.html</anchorfile><anchor>iint</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::box<int const>::inner") ==
            root + "box_const_inner.html");
        BOOST_TEST(s.url("lib::box<lib::cint>::inner") ==
            root + "box_const_inner.html");
        BOOST_TEST(s.url("lib::box<lib::cint const>::inner") ==
            root + "box_const_inner.html");
        BOOST_TEST(s.url("lib::box<lib::iint>::inner") ==
            root + "box_int_inner.html");
        BOOST_TEST(s.url("lib::box<int>::inner") ==
            root + "box_int_inner.html");
    }

    // A specialization that the tagfile spells with an alias is picked by
    // the alias, and by the type the alias names: `qz::str` is a typedef of
    // `qz::text` and the specialization is listed as `qz::cb<str>`, so
    // `qz::cb<str>::inner`, `qz::cb<qz::str>::inner` and
    // `qz::cb<qz::text>::inner` all get `cb_str_inner.html`, while
    // `qz::cb<int>::inner` gets `cb_inner.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testAliasInListedPattern()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="struct">
  <name>qz::cb</name>
  <filename>cb.html</filename>
  <templarg>class T</templarg>
  <class>qz::cb::inner</class>
</compound>
<compound kind="struct">
  <name>qz::cb::inner</name>
  <filename>cb_inner.html</filename>
</compound>
<compound kind="struct">
  <name>qz::cb&lt; str &gt;</name>
  <filename>cb_str.html</filename>
  <class>qz::cb&lt; str &gt;::inner</class>
</compound>
<compound kind="struct">
  <name>qz::cb&lt; str &gt;::inner</name>
  <filename>cb_str_inner.html</filename>
</compound>
<compound kind="struct">
  <name>qz::text</name>
  <filename>text.html</filename>
</compound>
<compound kind="namespace">
  <name>qz</name>
  <filename>qz.html</filename>
  <member kind="typedef">
    <type>qz::text</type><name>str</name>
    <anchorfile>qz.html</anchorfile><anchor>str</anchor>
    <arglist></arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("qz::cb<str>::inner") == root + "cb_str_inner.html");
        BOOST_TEST(s.url("qz::cb<qz::str>::inner") ==
            root + "cb_str_inner.html");
        BOOST_TEST(s.url("qz::cb<qz::text>::inner") ==
            root + "cb_str_inner.html");
        BOOST_TEST(s.url("qz::cb<int>::inner") == root + "cb_inner.html");
    }

    // A function template that lists the written arguments is the
    // specialization only when the written parameters match it too:
    // `lib::tf<int>(int)` gets the specialization `tf<int>` at `#tfi`, but
    // `lib::tf<int>(int, int)` gets the two-parameter overload at `#tfq`,
    // and the same holds for `lib::mb<long>::mf<int>(int)`, which gets
    // `#lmf`, and `lib::mb<long>::mf<int>(int, int)`, which gets `#qmf`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testFunctionTemplateParametersDecide()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>tf</name>
    <anchorfile>lib.html</anchorfile><anchor>tfp</anchor>
    <arglist>(T x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>tf</name>
    <anchorfile>lib.html</anchorfile><anchor>tfq</anchor>
    <arglist>(T x, int y)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>tf&lt; int &gt;</name>
    <anchorfile>lib.html</anchorfile><anchor>tfi</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::mb</name>
  <filename>mb.html</filename>
  <templarg>class T</templarg>
  <member kind="function">
    <type>void</type><name>mf</name>
    <anchorfile>mb.html</anchorfile><anchor>pmf</anchor>
    <arglist>(U x)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>mf</name>
    <anchorfile>mb.html</anchorfile><anchor>qmf</anchor>
    <arglist>(U x, int y)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>mf&lt; int &gt;</name>
    <anchorfile>mb.html</anchorfile><anchor>lmf</anchor>
    <arglist>(int x)</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        auto const lib = [&](std::string_view anchor)
        {
            return root + "lib.html#" + std::string(anchor);
        };
        BOOST_TEST(s.url("lib::tf<int>(int)") == lib("tfi"));
        BOOST_TEST(s.url("lib::tf<int>(int, int)") == lib("tfq"));
        BOOST_TEST(s.url("lib::tf<long>(long, int)") == lib("tfq"));
        BOOST_TEST(s.url("lib::tf(long, int)") == lib("tfq"));
        BOOST_TEST(s.url("lib::mb<long>::mf<int>(int)") ==
            root + "mb.html#lmf");
        BOOST_TEST(s.url("lib::mb<long>::mf<int>(int, int)") ==
            root + "mb.html#qmf");
    }

    // Written parameters that match no overload exactly take the first
    // overload of the set, the one the bare name gives:
    // `lib::get<0>(lib::tuple<int>&)` matches none of the three `get`
    // overloads, so `s.url("lib::get")` and
    // `s.url("lib::get<0>(lib::tuple<int>&)")` are both `lib/get-0e.html`.
    // Parameters that match a listed overload exactly take it:
    // `lib::swap<lib::basic_string<char>>` with two `basic_string<char>&`
    // parameters gets the listed specialization at `lib/swap-02.html`, and
    // not the first two-parameter overload at `lib/swap-01.html`.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testFunctionTemplateParametersNeedExactMatch()
    {
        Symbols s;
        s.insert(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>int&amp;</type><name>get</name>
    <anchorfile>lib/get-0e.html</anchorfile><anchor/>
    <arglist>(tuple&lt; Ts... &gt;&amp;)</arglist>
  </member>
  <member kind="function">
    <type>int const&amp;</type><name>get</name>
    <anchorfile>lib/get-0f.html</anchorfile><anchor/>
    <arglist>(tuple&lt; Ts... &gt; const&amp;)</arglist>
  </member>
  <member kind="function">
    <type>T&amp;</type><name>get</name>
    <anchorfile>lib/get-0c.html</anchorfile><anchor/>
    <arglist>(tuple&lt; Ts... &gt;&amp;)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>swap</name>
    <anchorfile>lib/swap-01.html</anchorfile><anchor/>
    <arglist>(T&amp;, T&amp;)</arglist>
  </member>
  <member kind="function">
    <type>void</type><name>swap&lt; basic_string&lt; char &gt; &gt;</name>
    <anchorfile>lib/swap-02.html</anchorfile><anchor/>
    <arglist>(basic_string&lt; char &gt;&amp;, basic_string&lt; char &gt;&amp;)</arglist>
  </member>
</compound>
</tagfile>
)");
        std::string const root(base_);
        BOOST_TEST(s.url("lib::get") == root + "lib/get-0e.html");
        BOOST_TEST(s.url("lib::get<0>") == root + "lib/get-0e.html");
        BOOST_TEST(s.url("lib::get<0>(lib::tuple<int>&)") ==
            root + "lib/get-0e.html");
        BOOST_TEST(s.url(
            "lib::swap<lib::basic_string<char>>"
            "(lib::basic_string<char>&, lib::basic_string<char>&)") ==
            root + "lib/swap-02.html");
    }

    // What the index keeps for an entry is a few tens of bytes plus its
    // strings, not a symbol: 4000 classes with four members each give 20001
    // entries, each member taking `(int, std::string const&)`, and the
    // average is under 160 bytes per entry after `shrink_to_fit`, counting
    // the member lists of the scopes and the texts of the declarations.
    //
    // # Complexity
    //
    // O(n) to write and index the fixture of n characters.
    void
    testEntriesAreSlim()
    {
        std::size_t const count = 4000;
        detail::tagfile::TagfileIndex index;
        BOOST_TEST(index.insert(manyClasses(count), base_).has_value());
        index.shrink_to_fit();
        BOOST_TEST(index.size() == count * 5 + 1);
        std::size_t const perEntry =
            TagfileIndexTestAccess::byteSize(index) / index.size();
        BOOST_TEST(perEntry < 160);
    }

    // Shrinking an index drops no entry and changes no answer: the test
    // shrinks the index once, then every reference of the fixture finds
    // the URL its tagfile gives it, or nothing for `lib::missing`, and the
    // index holds no more bytes than before the call. A table that lost an entry would give
    // another URL or nothing for one of the references.
    //
    // # Complexity
    //
    // O(n) to read and index the fixture of n characters; the
    // test then makes a fixed number of lookups.
    void
    testShrinkToFit()
    {
        std::string_view const text = R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <member kind="function">
    <type>void</type><name>f</name>
    <anchorfile>lib.html</anchorfile><anchor>f</anchor>
    <arglist>(int x)</arglist>
  </member>
  <member kind="typedef">
    <type>widget</type><name>widget_td</name>
    <anchorfile>lib.html</anchorfile><anchor>widget_td</anchor>
    <arglist></arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::widget</name>
  <filename>widget.html</filename>
  <member kind="function">
    <type>void</type><name>m</name>
    <anchorfile>widget.html</anchorfile><anchor>m</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::derived</name>
  <filename>derived.html</filename>
  <base>widget</base>
</compound>
<compound kind="class">
  <name>lib::box</name>
  <filename>box.html</filename>
  <templarg>class T</templarg>
</compound>
<compound kind="class">
  <name>lib::box&lt; int &gt;</name>
  <filename>box_int.html</filename>
</compound>
</tagfile>
)";
        detail::tagfile::TagfileIndex index;
        BOOST_TEST(index.insert(text, base_).has_value());
        std::size_t const before = TagfileIndexTestAccess::byteSize(index);

        index.shrink_to_fit();
        BOOST_TEST(TagfileIndexTestAccess::byteSize(index) <= before);
        std::string const base(base_);
        std::vector<std::pair<std::string_view, std::optional<std::string>>> const
            expected{
                {"lib", base + "lib.html"},
                {"lib::f(int)", base + "lib.html#f"},
                {"lib::widget_td::m", base + "widget.html#m"},
                {"lib::derived::m", base + "widget.html#m"},
                {"lib::box", base + "box.html"},
                {"lib::box<int>", base + "box_int.html"},
                {"lib::box<long>", base + "box.html"},
                {"lib::missing", std::nullopt}};
        for (auto const& [reference, url]: expected)
        {
            BOOST_TEST(tagfileUrl(index, reference) == url);
        }
    }

    // Run the tests of the suite.
    void
    run()
    {
        testBaseUrlsAreNormalized();
        testAuthorityIsNotEncoded();
        testTrailingContent();
        testManyBasesResolveInLinearTime();
        testManySpecializationsResolveInLinearTime();
        testListedArgumentsAreFoundByText();
        testManySpecializationsIndexInLinearTime();
        testInsertAddsEachEntry();
        testShrinkToFit();
        testOnlySpecializationsListed();
        testDefaultsNamingParameters();
        testConstrainedSpecializations();
        testTypeConstrainedParameters();
        testNonTypeParameterTypes();
        testConstrainedAndMoreSpecialized();
        testNonDeducedArguments();
        testQualifiedClassArguments();
        testSpecializationsNamedFromAnotherNamespace();
        testAliasTemplatesAreTypedefs();
        testEmptyArgumentList();
        testTagfileOrderDoesNotDecideBases();
        testPendingBaseIsAnswered();
        testPendingSpecializationBaseIsAnswered();
        testPickBeforePartialSpecialization();
        testGuessBeforeExplicitSpecialization();
        testCloserClassTakesTheBase();
        testPendingAliasTargetIsAnswered();
        testTagfileAddedLaterResolvesEarlierNames();
        testInferredNamespaceTakesTheKindOfItsCompound();
        testNamesReachAnInferredNamespace();
        testFailedAddLeavesIndexUnchanged();
        testMatchAcrossTagfiles();
        testInlineNamespaceSeesThroughEarlierEntries();
        testInlineNamespaceIsNoClassOfALaterTagfile();
        testArrayParametersOfOverloads();
        testDuplicateOfLaterTagfileIsLeftOut();
        testCompoundReadKeepsFirstTexts();
        testAliasInsideBaseCycle();
        testLongChainOfAliasesReachesItsEnd();
        testNamesNamingEachOtherEnd();
        testChainOfNames();
        testCycleKeepsItsAnswers();
        testPendingBase();
        testSignaturesOwnTheirParse();
        testListedTextAndArgumentsPickTheSame();
        testConceptChangesParsedParameter();
        testLaterTagfileEndsACycle();
        testSpecializationsOverloadingOneName();
        testOverloadsByParameters();
        testQualifiers();
        testDeclarationOnlyWordsAreStripped();
        testSpecializationWithUnreadArguments();
        testEarlierTagfileAnswersForOtherSpelling();
        testClassTemplateSpecializations();
        testSmallTagfileLookup();
        testMemberOfInstantiationBySpecialization();
        testFunctionMembersOfInstantiation();
        testFunctionTemplateSpecialization();
        testFunctionTemplateOfPickedClass();
        testAliasArgumentsPickSpecializations();
        testAliasOfConstType();
        testAliasInListedPattern();
        testFunctionTemplateParametersDecide();
        testFunctionTemplateParametersNeedExactMatch();
        testBaseMembers();
        testTypedefStep();
        testTypedefChain();
        testUsingDeclarationsAsCopies();
        testTemplateArgumentsOfTypedefsAndBases();
        testTypedefOfQualifiedType();
        testDefaultTemplateArguments();
        testPartialSpecializationsOfTypedefsAndBases();
        testScopedEnumerators();
        testUnscopedEnumerators();
        testInferredInlineNamespace();
        testNamespaceWithoutEvidenceIsNotInline();
        testPlaceholderParametersAreUnknown();
        testUnreadableParametersFallBackToTheName();
        testOperatorsAndConversions();
        testTagfilesShareNamespaces();
        testSymbolsWithoutAnAnchorFileAreLeftOut();
        testTagfileWrittenByMrdocs();
        testInsertFile();
        testLoadTagfiles();
        testStrayAmpersandIsRejected();
        testEntriesAreSlim();
    }
};

TEST_SUITE(
    TagfileIndexTest,
    "clang.mrdocs.detail.Corpus.TagfileIndex");

using detail::tagfile::TagfileIndex;

/*  The cases that read a tagfile held as text and look up the names it lists. */
struct TagfileIndexAddTest
{
    // The base URL `read` reads a tagfile under, so a lookup returns a URL
    // under it, as `https://example.org/ref/ns/outer.html` for the class
    // `ns::outer`. A case that reads under another base URL, as
    // `testBaseUrlSlash` does, calls `load` itself.
    static
    constexpr std::string_view baseUrl_ = "https://example.org/ref/";

    /*  A set of tagfiles read into one index, held so that a case can look
        names up in it.
    */
    struct Loaded
    {
        /*  The index every tagfile `load` reads is added to.

            A `load` that fails leaves it as it was, so a case that reads a
            bad tagfile after a good one still finds the entries of the
            good one.
        */
        TagfileIndex files;

        /*  Read one tagfile and add its entries to `files`.

            @return Nothing, or the error `TagfileIndex::insert` gives.
        */
        Expected<void>
        load(std::string_view contents, std::string_view baseUrl)
        {
            return files.insert(contents, baseUrl);
        }

        /*  The URL the tagfiles document a qualified name at, or nothing when none lists it. */
        std::optional<std::string>
        find(std::string_view name) const
        {
            return tagfileUrl(files, name);
        }

        /*  Whether the index lists no entry. */
        bool
        empty() const noexcept
        {
            return files.size() == 0;
        }

        /*  The number of entries the index lists. */
        std::size_t
        size() const noexcept
        {
            return files.size();
        }
    };

    /*  A `Loaded` that read one tagfile under `baseUrl_`, expected to be readable.

        `BOOST_TEST` fails the case otherwise.
    */
    static
    Loaded
    read(std::string_view contents)
    {
        Loaded loaded;
        Expected<void> const result = loaded.load(contents, baseUrl_);
        BOOST_TEST(result.has_value());
        return loaded;
    }

    /*  A tagfile with no root element, as a failed download leaves, is
        rejected, while an empty root is read and documents nothing.
    */
    void
    testEmptyFile()
    {
        Loaded index;
        BOOST_TEST(!index.load("", baseUrl_));
        BOOST_TEST(!index.load(
            "<?xml version=\"1.0\"?>\n", baseUrl_));
        BOOST_TEST(!index.load("</tagfile>", baseUrl_));
        BOOST_TEST(index.load("<tagfile/>", baseUrl_).has_value());
        BOOST_TEST(index.load(
            "<tagfile></tagfile>", baseUrl_).has_value());
        BOOST_TEST(index.empty());
    }

    /*  A compound and its member are each an entry: the class `ns::outer`
        links to its page and its method `method` to its own page.
    */
    void
    testCompoundAndMember()
    {
        Loaded const index = read(
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<tagfile>
<compound kind="class">
  <name>ns::outer</name>
  <filename>ns/outer.html</filename>
  <member kind="function">
    <type>void</type>
    <name>method</name>
    <anchorfile>ns/outer/method.html</anchorfile>
    <anchor/>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::outer") ==
            "https://example.org/ref/ns/outer.html");
        BOOST_TEST(index.find("ns::outer::method") ==
            "https://example.org/ref/ns/outer/method.html");
    }

    /*  A member with the file of its compound as its anchor file links to that file and anchor.

        An example is `ns::f`, at `ns.html#a1b2c3`.
    */
    void
    testAnchorOnTheAnchorFile()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>ns</name>
  <filename>ns.html</filename>
  <member kind="function">
    <name>f</name>
    <anchorfile>ns.html</anchorfile>
    <anchor>a1b2c3</anchor>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::f") ==
            "https://example.org/ref/ns.html#a1b2c3");
    }

    /*  A member with no anchor file takes the file of its compound and its own anchor.

        An example is `ns::s::value`, at `ns/s.html#abc`.
    */
    void
    testMemberWithoutAnchorFile()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="struct">
  <name>ns::s</name>
  <filename>ns/s.html</filename>
  <member kind="variable">
    <name>value</name>
    <anchor>abc</anchor>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::s::value") ==
            "https://example.org/ref/ns/s.html#abc");
    }

    /*  A compound or a member with no anchor file is not an entry.

        A link to it would lead to the top of the documentation set.
    */
    void
    testEntriesWithoutAnAnchorFile()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="class">
  <name>ns::c</name>
  <member kind="function">
    <name>f</name>
    <anchor>a1</anchor>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(!index.find("ns::c"));
        BOOST_TEST(!index.find("ns::c::f"));
    }

    /*  The entity references in a name are read as their characters.

        So `ns::operator<<` and `ns::operator&&` are found.
    */
    void
    testEntities()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>ns</name>
  <member kind="function">
    <name>operator&lt;&lt;</name>
    <anchorfile>ns/shift.html</anchorfile>
  </member>
  <member kind="function">
    <name>operator&amp;&amp;</name>
    <anchorfile>ns/and.html</anchorfile>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::operator<<") ==
            "https://example.org/ref/ns/shift.html");
        BOOST_TEST(index.find("ns::operator&&") ==
            "https://example.org/ref/ns/and.html");
    }

    /*  A character reference, decimal or hexadecimal, is read as the character it names.

        `ns&#58;&#x3A;inner` is `ns::inner`.
    */
    void
    testCharacterReferences()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>ns&#58;&#x3A;inner</name>
  <filename>ns/inner.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::inner") ==
            "https://example.org/ref/ns/inner.html");
    }

    /*  A base URL is joined with the anchor file whether or not it ends in
        a slash: `https://example.org/d/` and `https://example.org/d` both
        give `https://example.org/d/p.html` for the class `a`.
    */
    void
    testBaseUrlSlash()
    {
        std::string_view const contents =
            "<tagfile><compound kind=\"class\"><name>a</name>"
            "<filename>p.html</filename></compound></tagfile>";
        for (std::string_view const base: {
            "https://example.org/d/",
            "https://example.org/d"})
        {
            Loaded index;
            BOOST_TEST(index.load(contents, base).has_value());
            BOOST_TEST(index.find("a") == "https://example.org/d/p.html");
        }
    }

    /*  A base URL that is not a URL, one that starts with a name and a colon
        with no `//` after them, is used as written: the file follows it
        with no separator, an anchor still follows a `#`, and nothing in the
        prefix is percent-encoded. The file and the anchor are encoded as
        under a URL.
    */
    void
    testNonUrlPrefixIsUsedAsWritten()
    {
        std::string_view const contents =
            "<tagfile><compound kind=\"class\"><name>a</name>"
            "<filename>geom/circle.html</filename>"
            "<member kind=\"function\"><type>void</type><name>f</name>"
            "<anchorfile>geom/circle.html</anchorfile>"
            "<anchor>g h</anchor><arglist>()</arglist></member>"
            "</compound></tagfile>";
        Loaded index;
        BOOST_TEST(index.load(contents, "docs:geom:").has_value());
        BOOST_TEST(index.find("a") == "docs:geom:geom/circle.html");
        BOOST_TEST(index.find("a::f") == "docs:geom:geom/circle.html#g%20h");

        Loaded odd;
        BOOST_TEST(odd.load(contents, "docs:{a b}/../x").has_value());
        BOOST_TEST(odd.find("a") == "docs:{a b}/../xgeom/circle.html");

        using detail::tagfile::isNonUrlPrefix;
        BOOST_TEST(isNonUrlPrefix("docs:geom:"));
        BOOST_TEST(!isNonUrlPrefix("https://h/a"));
        BOOST_TEST(!isNonUrlPrefix("//h/a"));
        BOOST_TEST(!isNonUrlPrefix("/a:b"));
        BOOST_TEST(!isNonUrlPrefix("../a:b"));
        BOOST_TEST(!isNonUrlPrefix(":a"));
    }

    /*  The elements a tagfile writes and a lookup has no use for are
        skipped, children and all: the class `ns::derived` and its
        enumeration `color` are entries, while the nested `<class>`
        reference `ns::derived::nested` and the base `ns::base` are not.
    */
    void
    testUnknownElementsAreSkipped()
    {
        Loaded const index = read(
            R"(<?xml version="1.0"?>
<!-- a comment, and one <compound> that is not real -->
<tagfile doxygen_version="1.9.8">
<compound kind="class">
  <name>ns::derived</name>
  <filename>ns/derived.html</filename>
  <base protection="public">ns::base</base>
  <templarg><type>class T</type></templarg>
  <class kind="class">ns::derived::nested</class>
  <member kind="enumeration">
    <name>color</name>
    <anchorfile>ns/derived.html</anchorfile>
    <anchor>e1</anchor>
    <enumvalue file="ns/derived.html" anchor="v1">red</enumvalue>
  </member>
  <docanchor file="ns/derived.html">notes</docanchor>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::derived") ==
            "https://example.org/ref/ns/derived.html");
        BOOST_TEST(index.find("ns::derived::color") ==
            "https://example.org/ref/ns/derived.html#e1");
        // The nested class is named by a `<class>` reference here, and is
        // recorded from its own compound instead, so nothing about it is
        // learned from this one.
        BOOST_TEST(!index.find("ns::derived::nested"));
        BOOST_TEST(!index.find("ns::base"));
    }

    /*  Doxygen nests `<enumvalue>` only in the `<member>` of a scoped
        enumeration, so an enumerator is named under its enumeration and
        never under the enclosing scope: `geom::fill::solid` is found while
        `geom::solid` is not, and the enumerator `none` of `mode` is not
        hoisted, so the function named `none` in `geom` is still the one
        found as `geom::none`.

        An enumerator with a file that is not an anchor file is left out, as
        `geom::fill::lost` is for `file="/elsewhere.html"`, and one with no
        file takes the file of its enumeration, as `geom::fill::dotted`
        does.
    */
    void
    testEnumerators()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>geom</name>
  <filename>namespacegeom.html</filename>
  <member kind="enumeration">
    <name>fill</name>
    <anchorfile>namespacegeom.html</anchorfile>
    <anchor>e1</anchor>
    <enumvalue file="namespacegeom.html" anchor="e1v1">solid</enumvalue>
    <enumvalue file=" other.html " anchor=" e1v2 ">hollow</enumvalue>
    <enumvalue anchor="e1v3">dotted</enumvalue>
    <enumvalue file="/elsewhere.html" anchor="e1v4">lost</enumvalue>
  </member>
  <member kind="enumeration">
    <name>mode</name>
    <anchorfile>namespacegeom.html</anchorfile>
    <anchor>e2</anchor>
    <enumvalue anchor="e2v1">none</enumvalue>
  </member>
  <member kind="function">
    <name>none</name>
    <anchorfile>namespacegeom.html</anchorfile>
    <anchor>f1</anchor>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("geom::fill::solid") ==
            "https://example.org/ref/namespacegeom.html#e1v1");
        BOOST_TEST(!index.find("geom::solid"));
        BOOST_TEST(index.find("geom::fill::hollow") ==
            "https://example.org/ref/other.html#e1v2");
        BOOST_TEST(!index.find("geom::hollow"));
        BOOST_TEST(index.find("geom::fill::dotted") ==
            "https://example.org/ref/namespacegeom.html#e1v3");
        BOOST_TEST(!index.find("geom::fill::lost"));
        BOOST_TEST(!index.find("geom::lost"));
        BOOST_TEST(index.find("geom::mode::none") ==
            "https://example.org/ref/namespacegeom.html#e2v1");
        BOOST_TEST(index.find("geom::none") ==
            "https://example.org/ref/namespacegeom.html#f1");
    }

    /*  Doxygen lists the members of the global namespace in the compound of
        the file that declares them, which is not a symbol itself: the
        function `f` and the variable `v` are found by their bare names,
        while the file `core.h` and `core.h::f` are not.
    */
    void
    testFileCompound()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="file">
  <name>core.h</name>
  <filename>core_8h.html</filename>
  <namespace>ns</namespace>
  <member kind="function">
    <name>f</name>
    <anchorfile>core_8h.html</anchorfile>
    <anchor>a1</anchor>
  </member>
  <member kind="variable">
    <name>v</name>
    <anchor>a2</anchor>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("f") ==
            "https://example.org/ref/core_8h.html#a1");
        BOOST_TEST(index.find("v") ==
            "https://example.org/ref/core_8h.html#a2");
        BOOST_TEST(!index.find("core.h"));
        BOOST_TEST(!index.find("core.h::f"));
        BOOST_TEST(index.size() == 2);
    }

    /*  Some tagfiles, cppreference's among them, write a member's parameter
        list into its name, or the header that tells an overload apart. An
        entry is keyed as a reference would be, without either, so
        `ns::vec::at` is found for the name `at (size_type) const`.

        The `()` of a call operator is part of the name and is kept, so
        `ns::vec::operator()` is found for the name `operator()(int)`. The
        header in `find (<algorithm>)` is stripped with the parameter list,
        so `ns::vec::find` is the first of the two entries named `find`.
    */
    void
    testParameterListInName()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="class">
  <name>ns::vec</name>
  <filename>ns/vec.html</filename>
  <member kind="function">
    <name>operator[](size_type)</name>
    <anchorfile>ns/vec/subscript.html</anchorfile>
  </member>
  <member kind="function">
    <name>at (size_type) const</name>
    <anchorfile>ns/vec/at.html</anchorfile>
  </member>
  <member kind="function">
    <name>operator()(int)</name>
    <anchorfile>ns/vec/call.html</anchorfile>
  </member>
  <member kind="function">
    <name>operator()</name>
    <anchorfile>ns/vec/call-again.html</anchorfile>
  </member>
  <member kind="function">
    <name>operator bool</name>
    <anchorfile>ns/vec/conversion.html</anchorfile>
  </member>
  <member kind="function">
    <name>operator vec&lt;&gt;</name>
    <anchorfile>ns/vec/to-default.html</anchorfile>
  </member>
  <member kind="function">
    <name>find (&lt;algorithm&gt;)</name>
    <anchorfile>ns/vec/find.html</anchorfile>
  </member>
  <member kind="function">
    <name>find (&lt;string&gt;)</name>
    <anchorfile>ns/vec/find-string.html</anchorfile>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::vec::operator bool") ==
            "https://example.org/ref/ns/vec/conversion.html");
        BOOST_TEST(index.find("ns::vec::operator[](size_type)") ==
            "https://example.org/ref/ns/vec/subscript.html");
        BOOST_TEST(index.find("ns::vec::operator[]") ==
            "https://example.org/ref/ns/vec/subscript.html");
        BOOST_TEST(index.find("ns::vec::at") ==
            "https://example.org/ref/ns/vec/at.html");
        BOOST_TEST(index.find("ns::vec::operator()") ==
            "https://example.org/ref/ns/vec/call.html");
        BOOST_TEST(index.find("ns::vec::find") ==
            "https://example.org/ref/ns/vec/find.html");
    }

    /*  A compound that is not a scope, such as a page or a group, contributes nothing, not even the members it lists. */
    void
    testNonScopeCompounds()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="page">
  <name>intro</name>
  <filename>intro.html</filename>
</compound>
<compound kind="group">
  <name>algorithms</name>
  <filename>group__algorithms.html</filename>
  <member kind="function">
    <name>sort</name>
    <anchorfile>group__algorithms.html</anchorfile>
    <anchor>a1</anchor>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.empty());
    }

    /*  A tagfile the reader cannot make sense of is rejected and adds no
        entry: a document type declaration, a character data section, a
        document that is not a tagfile, a tag that never ends, an entity
        nothing defines, a character reference to a surrogate or past the
        end of Unicode or to a control character, a closing tag for the
        wrong element, and text where the root belongs.
    */
    void
    testRejectsWhatItCannotRead()
    {
        Loaded index;
        // A document type declaration.
        BOOST_TEST(!index.load(
            "<!DOCTYPE tagfile><tagfile></tagfile>", baseUrl_));
        // A character data section.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name><![CDATA[x]]></name>"
            "</compound></tagfile>", baseUrl_));
        // Something that is not a tagfile at all.
        BOOST_TEST(!index.load(
            "<doxygenindex></doxygenindex>", baseUrl_));
        // A tag that never ends.
        BOOST_TEST(!index.load("<tagfile><compound kind=", baseUrl_));
        // An entity reference nothing defines.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>&nbsp;</name>"
            "</compound></tagfile>", baseUrl_));
        // The same, inside a compound the reader skips.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"file\"><name>&nbsp;</name>"
            "</compound></tagfile>", baseUrl_));
        // A character reference to a surrogate, which is no character.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>&#xD800;</name>"
            "</compound></tagfile>", baseUrl_));
        // A character reference past the end of Unicode.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>&#x110000;</name>"
            "</compound></tagfile>", baseUrl_));
        // A character reference with something after its digits.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>&#65x;</name>"
            "</compound></tagfile>", baseUrl_));
        // A character reference to a control character XML forbids.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>&#0;</name>"
            "</compound></tagfile>", baseUrl_));
        // A closing tag for an element that is not the one open: in a
        // member, a compound the reader records, and one it skips.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><member><name>a</name>"
            "</compound></member></compound></tagfile>", baseUrl_));
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>a</filename>"
            "</compound></tagfile>", baseUrl_));
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"file\"><x></compound></x>"
            "</compound></tagfile>", baseUrl_));
        // Text where the root element should be, as in a JSON file.
        BOOST_TEST(!index.load("{\"a\": 1}", baseUrl_));
        // Nothing was recorded by any of them.
        BOOST_TEST(index.empty());
    }

    /*  Doxygen lists the values of a scoped enumeration inside its member.

        Those of an unscoped one are members of the enclosing scope. A value
        with no anchor file takes the file of its enumeration.
    */
    void
    testEnumValues()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>geom</name>
  <filename>namespacegeom.html</filename>
  <member kind="enumeration">
    <name>mode</name>
    <anchorfile>namespacegeom.html</anchorfile>
    <anchor>m</anchor>
    <enumvalue file="modes.html" anchor="m1">fast</enumvalue>
    <enumvalue anchor="m2">slow</enumvalue>
  </member>
  <member kind="enumeration">
    <name>fill</name>
    <anchorfile>namespacegeom.html</anchorfile>
    <anchor>f</anchor>
  </member>
  <member kind="enumvalue">
    <name>solid</name>
    <anchorfile>namespacegeom.html</anchorfile>
    <anchor>f1</anchor>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("geom::mode::fast") ==
            "https://example.org/ref/modes.html#m1");
        // A value that names no anchor file takes the one of its
        // enumeration.
        BOOST_TEST(index.find("geom::mode::slow") ==
            "https://example.org/ref/namespacegeom.html#m2");
        BOOST_TEST(!index.find("geom::fast"));
        BOOST_TEST(index.find("geom::solid") ==
            "https://example.org/ref/namespacegeom.html#f1");
    }

    /*  The root element ends the tagfile: what follows it, other than
        whitespace, a comment or a processing instruction, is rejected
        rather than ignored, after either form of the root.
    */
    void
    testContentAfterTheRoot()
    {
        Loaded index;
        BOOST_TEST(!index.load("<tagfile/></tagfile>", baseUrl_));
        BOOST_TEST(!index.load(
            "<tagfile></tagfile></tagfile>", baseUrl_));
        // Two tagfiles pasted together.
        BOOST_TEST(!index.load(
            "<tagfile></tagfile>\n<tagfile></tagfile>", baseUrl_));
        BOOST_TEST(!index.load("<tagfile/>\ntext", baseUrl_));
        BOOST_TEST(!index.load(
            "<tagfile></tagfile><!DOCTYPE tagfile>", baseUrl_));
        BOOST_TEST(!index.load("<tagfile/>&#0;", baseUrl_));
        BOOST_TEST(index.load(
            "<tagfile/>\n<!-- end -->\n<?pi?>\n", baseUrl_).has_value());
        BOOST_TEST(index.load(
            "<tagfile></tagfile>\n", baseUrl_).has_value());
        BOOST_TEST(index.empty());
    }

    /*  A file that stops in the middle is rejected rather than read as far
        as it goes: the contents are not a whole tagfile.
    */
    void
    testTruncatedFile()
    {
        Loaded index;
        // The root element is left open.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>ns::c</name>"
            "<filename>c.html</filename></compound>", baseUrl_));
        // A compound is left open.
        BOOST_TEST(!index.load(
            "<tagfile><compound kind=\"class\"><name>ns::c</name>",
            baseUrl_));
    }

    /*  When two compounds list one name, the first one read wins. */
    void
    testFirstTargetWins()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="class">
  <name>ns::c</name>
  <filename>first.html</filename>
</compound>
<compound kind="class">
  <name>ns::c</name>
  <filename>second.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::c") ==
            "https://example.org/ref/first.html");
    }

    /*  A specialization is a symbol of its own, with its own members, and a
        reference that gives no template arguments names the primary: the
        class `ns::box<3>` and its member `volume` are entries of their
        own, and `ns::box::volume` is the member of the primary.
    */
    void
    testSpecializationHasItsOwnSymbol()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="struct">
  <name>ns::box&lt;&gt;</name>
  <filename>ns/box-default.html</filename>
</compound>
<compound kind="struct">
  <name>ns::box&lt; 3 &gt;::lid</name>
  <filename>ns/box-3/lid.html</filename>
</compound>
<compound kind="struct">
  <name>ns::box&lt; 3 &gt;</name>
  <filename>ns/box-3.html</filename>
  <member kind="function">
    <name>volume</name>
    <anchorfile>ns/box-3/volume.html</anchorfile>
  </member>
</compound>
<compound kind="struct">
  <name>ns::box</name>
  <filename>ns/box.html</filename>
  <member kind="function">
    <name>volume</name>
    <anchorfile>ns/box/volume.html</anchorfile>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::box") ==
            "https://example.org/ref/ns/box.html");
        BOOST_TEST(index.find("ns::box::volume") ==
            "https://example.org/ref/ns/box/volume.html");
        BOOST_TEST(index.find("ns::box<3>") ==
            "https://example.org/ref/ns/box-3.html");
        BOOST_TEST(index.find("ns::box<3>::volume") ==
            "https://example.org/ref/ns/box-3/volume.html");
    }

    /*  An explicit specialization with an empty argument list is a specialization too.

        `ns::box<>::onlyspec` is found, and `ns::box::onlyspec` is not.
    */
    void
    testEmptyArgumentListSpecialization()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="struct">
  <name>ns::box&lt;&gt;</name>
  <filename>ns/spec.html</filename>
  <member kind="function">
    <name>onlyspec</name>
    <anchorfile>ns/spec.html</anchorfile>
    <anchor>a1</anchor>
  </member>
</compound>
<compound kind="struct">
  <name>ns::box</name>
  <filename>ns/box.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::box") ==
            "https://example.org/ref/ns/box.html");
        BOOST_TEST(!index.find("ns::box::onlyspec"));
        BOOST_TEST(index.find("ns::box<>::onlyspec") ==
            "https://example.org/ref/ns/spec.html#a1");
    }

    /*  An anchor file is a path inside the documentation set, so one
        written with a URL scheme, as a protocol-relative path or as an
        absolute path, is not an anchor file and is skipped: the classes
        `a`, `c` and `d` are not found, while `b`, with the anchor file
        `b.html?x=1:2`, is.
    */
    void
    testAnchorFileWithASchemeIsSkipped()
    {
        Loaded index;
        BOOST_TEST(index.load(
            "<tagfile><compound kind=\"class\"><name>a</name>"
            "<filename>javascript:alert(1)</filename></compound>"
            "<compound kind=\"class\"><name>b</name>"
            "<filename>b.html?x=1:2</filename></compound>"
            "<compound kind=\"class\"><name>c</name>"
            "<filename>//evil.example/x</filename></compound>"
            "<compound kind=\"class\"><name>d</name>"
            "<filename>/abs/d.html</filename></compound></tagfile>",
            "").has_value());
        BOOST_TEST(!index.find("a"));
        BOOST_TEST(index.find("b") == "./b.html?x=1:2");
        BOOST_TEST(!index.find("c"));
        BOOST_TEST(!index.find("d"));
    }

    /*  Under an empty base URL an anchor file stays a relative reference:
        the link starts with `./`, so one that a browser or AsciiDoc would
        read as something else (a backslash for a slash, a character
        reference for a scheme) is still a path.

        An anchor file that begins with a backslash or a control character
        is skipped, as those of `b`, `c` and `f` are.
    */
    void
    testEmptyBaseUrlKeepsAnchorFilesRelative()
    {
        Loaded index;
        BOOST_TEST(index.load(
            "<tagfile><compound kind=\"class\"><name>a</name>"
            "<filename>a.html</filename></compound>"
            "<compound kind=\"class\"><name>b</name>"
            "<filename>\\\\evil.example/a</filename></compound>"
            "<compound kind=\"class\"><name>c</name>"
            "<filename>\x01//evil.example/c</filename></compound>"
            "<compound kind=\"class\"><name>d</name>"
            "<filename>javascript&amp;#58;alert(1)</filename></compound>"
            "<compound kind=\"class\"><name>e</name>"
            "<filename>javascript&#58;alert(1)</filename></compound>"
            "<compound kind=\"class\"><name>f</name>"
            "<filename>&#10;//evil.example/f</filename></compound>"
            "</tagfile>",
            "").has_value());
        BOOST_TEST(index.find("a") == "./a.html");
        BOOST_TEST(!index.find("b"));
        BOOST_TEST(!index.find("c"));
        BOOST_TEST(index.find("d") == "./javascript&#58;alert(1)");
        BOOST_TEST(!index.find("e"));
        BOOST_TEST(!index.find("f"));
    }

    /*  The text of an anchor file or an anchor is read without the
        whitespace around it: a `<filename>` written across lines links to
        the file, and one that holds only whitespace names no anchor file.
    */
    void
    testWhitespaceAroundAnchorFileAndAnchor()
    {
        Loaded const index = read(
            "<tagfile>"
            "<compound kind=\"class\"><name>a</name>"
            "<filename>\n    dir/a.html\n  </filename>"
            "<member kind=\"function\"><name>f</name>"
            "<anchor>\t x1 \r\n</anchor></member></compound>"
            "<compound kind=\"class\"><name>b</name>"
            "<filename> \t\r\n </filename></compound>"
            "</tagfile>");
        BOOST_TEST(index.find("a") ==
            "https://example.org/ref/dir/a.html");
        BOOST_TEST(index.find("a::f") ==
            "https://example.org/ref/dir/a.html#x1");
        BOOST_TEST(!index.find("b"));
    }

    /*  The declaration is skipped whole, so every way of writing it reads
        the same: ours, Doxygen's with single quotes and a space before the
        `?>`, a lowercase encoding, no encoding, a byte order mark ahead of
        it, or no declaration at all.
    */
    void
    testDeclarationForms()
    {
        for (std::string_view const declaration: {
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>",
            "<?xml version='1.0' encoding='UTF-8' standalone='yes' ?>",
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
            "<?xml version=\"1.0\"?>",
            "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"UTF-8\"?>",
            ""})
        {
            std::string contents(declaration);
            contents +=
                "\n<tagfile><compound kind=\"class\"><name>ns::c</name>"
                "<filename>c.html</filename></compound></tagfile>\n";
            Loaded const index = read(contents);
            BOOST_TEST(index.find("ns::c") ==
                "https://example.org/ref/c.html");
        }
    }

    /*  The error names the line the reader is on when it meets text that
        cannot start a tagfile, and a newline written as a character
        reference is not a line break.

        The contents `x&#10;<tagfile/>` name line 1, because the `&#10;` is
        a character in the text and not a newline the reader counts.
    */
    void
    testTextNamesItsLine()
    {
        Loaded index;
        Expected<void> const json =
            index.load("\n{\"a\": 1}", baseUrl_);
        BOOST_TEST(!json.has_value());
        BOOST_TEST(json.error().reason() ==
            "text where a tagfile begins, on line 2");
        Expected<void> const reference =
            index.load("x&#10;<tagfile/>", baseUrl_);
        BOOST_TEST(!reference.has_value());
        BOOST_TEST(reference.error().reason() ==
            "text where a tagfile begins, on line 1");
        Expected<void> const references =
            index.load("x&#10;&#10;<tagfile/>", baseUrl_);
        BOOST_TEST(!references.has_value());
        BOOST_TEST(references.error().reason() ==
            "text where a tagfile begins, on line 1");
    }

    /*  MrDocs writes the global namespace as a compound with an empty name.

        So its member `init` is found as `init` and as `::init`.
    */
    void
    testGlobalNamespaceMembers()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name/>
  <filename>index.html</filename>
  <member kind="function">
    <type>void</type>
    <name>init</name>
    <anchorfile>init.html</anchorfile>
    <anchor/>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("init") ==
            "https://example.org/ref/init.html");
        BOOST_TEST(index.find("::init") ==
            "https://example.org/ref/init.html");
    }

    /*  A concept, a compound of its own, is found by its qualified name. */
    void
    testConceptCompound()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="concept">
  <name>ns::shape_like</name>
  <filename>conceptns_1_1shape__like.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("ns::shape_like") ==
            "https://example.org/ref/conceptns_1_1shape__like.html");
    }

    /*  The tagfile of the `lib` library, where Doxygen hoists the `v2` namespace
        into `lib`: it lists the class `lib::widget` in `lib` and the
        same class as `lib::v2::widget` in `lib::v2`, the function
        `lib::v2::make_widget`, the class `lib::v2::widget::part`, and the
        namespace `lib::detail` with its class `lib::detail::helper`.

        It is the input of the cases that read an inline namespace, each of
        which reads it with `read` and looks a name up, as
        `testInlineNamespaceHoistedClass` does for `lib::widget`.
    */
    static
    constexpr std::string_view inlineLib_ =
        R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>namespacelib.html</filename>
  <class kind="struct">lib::widget</class>
  <namespace>lib::v2</namespace>
  <namespace>lib::detail</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>namespacelib_1_1v2.html</filename>
  <class kind="struct">lib::v2::widget</class>
  <member kind="function">
    <type>widget</type>
    <name>make_widget</name>
    <anchorfile>namespacelib_1_1v2.html</anchorfile>
    <anchor>a1</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::v2::widget</name>
  <filename>structlib_1_1v2_1_1widget.html</filename>
  <member kind="function">
    <type>void</type>
    <name>draw</name>
    <anchorfile>structlib_1_1v2_1_1widget.html</anchorfile>
    <anchor>a2</anchor>
    <arglist>()</arglist>
  </member>
  <class kind="struct">lib::v2::widget::part</class>
</compound>
<compound kind="struct">
  <name>lib::v2::widget::part</name>
  <filename>structlib_1_1v2_1_1widget_1_1part.html</filename>
  <member kind="function">
    <type>void</type>
    <name>fit</name>
    <anchorfile>structlib_1_1v2_1_1widget_1_1part.html</anchorfile>
    <anchor>a3</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::detail</name>
  <filename>namespacelib_1_1detail.html</filename>
  <class kind="struct">lib::detail::helper</class>
</compound>
<compound kind="struct">
  <name>lib::detail::helper</name>
  <filename>structlib_1_1detail_1_1helper.html</filename>
</compound>
</tagfile>
)";

    /*  A name a reference spells without the inline namespace still links:
        `lib::widget` and `lib::v2::widget` give the same URL, as do the
        members of `widget`.
    */
    void
    testInlineNamespaceHoistedClass()
    {
        Loaded const index = read(inlineLib_);
        std::string const widget =
            "https://example.org/ref/structlib_1_1v2_1_1widget.html";
        BOOST_TEST(index.find("lib::v2::widget") == widget);
        BOOST_TEST(index.find("lib::widget") == widget);
        BOOST_TEST(index.find("lib::widget::draw") ==
            "https://example.org/ref/structlib_1_1v2_1_1widget.html#a2");
        BOOST_TEST(index.find("lib::widget::part") ==
            "https://example.org/ref/structlib_1_1v2_1_1widget_1_1part.html");
        BOOST_TEST(index.find("lib::widget::part::fit") ==
            "https://example.org/ref/"
            "structlib_1_1v2_1_1widget_1_1part.html#a3");
    }

    /*  The members of an inline namespace are found without it.

        `lib::make_widget` and `lib::v2::make_widget` give one URL.
    */
    void
    testInlineNamespaceMemberFunction()
    {
        Loaded const index = read(inlineLib_);
        BOOST_TEST(index.find("lib::make_widget") ==
            "https://example.org/ref/namespacelib_1_1v2.html#a1");
        BOOST_TEST(index.find("lib::v2::make_widget") ==
            "https://example.org/ref/namespacelib_1_1v2.html#a1");
    }

    /*  The inline namespace itself is not aliased to its parent: `lib` and `lib::v2` have their own URLs. */
    void
    testInlineNamespaceItself()
    {
        Loaded const index = read(inlineLib_);
        BOOST_TEST(index.find("lib") ==
            "https://example.org/ref/namespacelib.html");
        BOOST_TEST(index.find("lib::v2") ==
            "https://example.org/ref/namespacelib_1_1v2.html");
    }

    /*  A namespace that is not inline is never skipped over: `lib::helper` does not name `lib::detail::helper`. */
    void
    testDetailIsNotStripped()
    {
        Loaded const index = read(inlineLib_);
        BOOST_TEST(index.find("lib::detail::helper") ==
            "https://example.org/ref/structlib_1_1detail_1_1helper.html");
        BOOST_TEST(!index.find("lib::helper"));
        BOOST_TEST(!index.find("lib::v2::detail::helper"));
    }

    /*  A namespace no compound hoists is not inline, so no alias is made. */
    void
    testPlainNamespacesGetNoAliases()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>namespacelib.html</filename>
  <namespace>lib::inner</namespace>
</compound>
<compound kind="namespace">
  <name>lib::inner</name>
  <filename>namespacelib_1_1inner.html</filename>
  <class kind="struct">lib::inner::thing</class>
</compound>
<compound kind="struct">
  <name>lib::inner::thing</name>
  <filename>structthing.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::inner::thing"));
        BOOST_TEST(!index.find("lib::thing"));
        BOOST_TEST(index.size() == 3);
    }

    /*  A namespace that the inline namespace holds is hoisted into the
        outer one too, the shape nlohmann/json has: `nl::literals` and
        `nl::abi::literals` give the same URL, as do `nl::basic_json` and
        `nl::abi::basic_json`.
    */
    void
    testNestedInlineNamespaces()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>nl</name>
  <filename>nl.html</filename>
  <class kind="class">nl::basic_json</class>
  <namespace>nl::abi</namespace>
  <namespace>nl::literals</namespace>
</compound>
<compound kind="namespace">
  <name>nl::abi</name>
  <filename>abi.html</filename>
  <class kind="class">nl::abi::basic_json</class>
  <namespace>nl::abi::literals</namespace>
</compound>
<compound kind="namespace">
  <name>nl::abi::literals</name>
  <filename>lit.html</filename>
  <member kind="function">
    <type>json</type>
    <name>operator""_json</name>
    <anchorfile>lit.html</anchorfile>
    <anchor>a9</anchor>
    <arglist>(const char *s, std::size_t n)</arglist>
  </member>
</compound>
<compound kind="class">
  <name>nl::abi::basic_json</name>
  <filename>cls.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("nl::basic_json") ==
            "https://example.org/ref/cls.html");
        BOOST_TEST(index.find("nl::abi::basic_json") ==
            "https://example.org/ref/cls.html");
        BOOST_TEST(index.find("nl::literals") ==
            "https://example.org/ref/lit.html");
        BOOST_TEST(index.find("nl::abi::literals") ==
            "https://example.org/ref/lit.html");
    }

    /*  Two inline siblings that each hold a class and a function of the
        same name: the classes `lib::a` and `lib::b` link through the
        sibling that holds them, and `lib::f` is the function of the first
        sibling that holds one, `lib::v1`, because C++ would leave the name
        itself ambiguous.
    */
    void
    testAmbiguousAliasIsDropped()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="struct">lib::a</class>
  <class kind="struct">lib::b</class>
  <namespace>lib::v1</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v1</name>
  <filename>v1.html</filename>
  <class kind="struct">lib::v1::a</class>
  <member kind="function">
    <type>void</type>
    <name>f</name>
    <anchorfile>v1.html</anchorfile>
    <anchor>f1</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="struct">lib::v2::b</class>
  <member kind="function">
    <type>void</type>
    <name>f</name>
    <anchorfile>v2.html</anchorfile>
    <anchor>f2</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::v1::a</name>
  <filename>a.html</filename>
</compound>
<compound kind="struct">
  <name>lib::v2::b</name>
  <filename>b.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::a") == "https://example.org/ref/a.html");
        BOOST_TEST(index.find("lib::b") == "https://example.org/ref/b.html");
        BOOST_TEST(index.find("lib::v1::f"));
        BOOST_TEST(index.find("lib::v2::f"));
        // Both namespaces are inline, so `lib::f` is the first of the two
        // functions of that name, as it is in a corpus
        BOOST_TEST(index.find("lib::f") == index.find("lib::v1::f"));
    }

    /*  Two namespaces and a plain one that holds every name of both: neither is taken as inline.

        Neither supplies a name of its own.
    */
    void
    testSiblingsCoveringEachOtherAreNotInline()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>t2</name>
  <filename>t2.html</filename>
  <class kind="struct">t2::x</class>
  <class kind="struct">t2::y</class>
  <namespace>t2::a</namespace>
  <namespace>t2::b</namespace>
  <namespace>t2::s</namespace>
</compound>
<compound kind="namespace">
  <name>t2::a</name>
  <filename>a.html</filename>
  <class kind="struct">t2::a::x</class>
</compound>
<compound kind="namespace">
  <name>t2::b</name>
  <filename>b.html</filename>
  <class kind="struct">t2::b::y</class>
</compound>
<compound kind="namespace">
  <name>t2::s</name>
  <filename>s.html</filename>
  <class kind="struct">t2::s::x</class>
  <class kind="struct">t2::s::y</class>
</compound>
<compound kind="struct">
  <name>t2::a::x</name>
  <filename>ax.html</filename>
</compound>
<compound kind="struct">
  <name>t2::b::y</name>
  <filename>by.html</filename>
</compound>
<compound kind="struct">
  <name>t2::s::x</name>
  <filename>sx.html</filename>
</compound>
<compound kind="struct">
  <name>t2::s::y</name>
  <filename>sy.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("t2::a::x"));
        BOOST_TEST(!index.find("t2::x"));
        BOOST_TEST(!index.find("t2::y"));
    }

    /*  A versioning layout: `v1` is an ordinary namespace that holds a
        `widget` as `v2` does, and a `legacy` that `lib` does not list.
        Only `v2` is inline, so `lib::widget` links to it and `v1` gets
        no alias.
    */
    void
    testSiblingVersionNamespaceIsNotInline()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::widget</class>
  <namespace>lib::v1</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v1</name>
  <filename>v1.html</filename>
  <class kind="class">lib::v1::widget</class>
  <class kind="class">lib::v1::legacy</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::widget</class>
</compound>
<compound kind="class">
  <name>lib::v1::widget</name>
  <filename>w1.html</filename>
  <member kind="function">
    <type>void</type>
    <name>old_draw</name>
    <anchorfile>w1.html</anchorfile>
    <anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::v1::legacy</name>
  <filename>legacy.html</filename>
</compound>
<compound kind="class">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::widget") ==
            "https://example.org/ref/w2.html");
        BOOST_TEST(index.find("lib::v1::widget") ==
            "https://example.org/ref/w1.html");
        BOOST_TEST(!index.find("lib::legacy"));
        BOOST_TEST(!index.find("lib::widget::old_draw"));
    }

    /*  An ordinary namespace that holds a `detail` of its own, beside an
        inline namespace that holds one too: `lib` does not list
        `lib::view`, so `ranges` is no inline namespace and gets no alias.
    */
    void
    testSiblingWithSameDetailNamespaceIsNotInline()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="struct">lib::widget</class>
  <namespace>lib::detail</namespace>
  <namespace>lib::ranges</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="struct">lib::v2::widget</class>
  <namespace>lib::v2::detail</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2::detail</name>
  <filename>v2detail.html</filename>
  <class kind="struct">lib::v2::detail::core_impl</class>
</compound>
<compound kind="namespace">
  <name>lib::ranges</name>
  <filename>ranges.html</filename>
  <class kind="struct">lib::ranges::view</class>
  <namespace>lib::ranges::detail</namespace>
</compound>
<compound kind="namespace">
  <name>lib::ranges::detail</name>
  <filename>rdetail.html</filename>
  <class kind="struct">lib::ranges::detail::range_impl</class>
</compound>
<compound kind="struct">
  <name>lib::v2::widget</name>
  <filename>w.html</filename>
</compound>
<compound kind="struct">
  <name>lib::v2::detail::core_impl</name>
  <filename>core.html</filename>
</compound>
<compound kind="struct">
  <name>lib::ranges::view</name>
  <filename>view.html</filename>
</compound>
<compound kind="struct">
  <name>lib::ranges::detail::range_impl</name>
  <filename>range.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::widget") ==
            "https://example.org/ref/w.html");
        BOOST_TEST(index.find("lib::detail") ==
            "https://example.org/ref/v2detail.html");
        BOOST_TEST(index.find("lib::detail::core_impl") ==
            "https://example.org/ref/core.html");
        BOOST_TEST(!index.find("lib::view"));
        BOOST_TEST(!index.find("lib::detail::range_impl"));
        BOOST_TEST(index.find("lib::ranges::view") ==
            "https://example.org/ref/view.html");
    }

    /*  A scope that holds two inline namespaces, as `a` holds `a::v1` and
        `a::w`, resolves a name with either left out or with both: `a::x`,
        `a::y`, `a::v1::y`, `a::w::y` and `a::v1::w::y` all resolve, and the
        `y` names give the same URL.
    */
    void
    testTwoInlineNamespacesInOneKey()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>a</name>
  <filename>a.html</filename>
  <class kind="struct">a::x</class>
  <class kind="struct">a::y</class>
  <namespace>a::v1</namespace>
  <namespace>a::w</namespace>
</compound>
<compound kind="namespace">
  <name>a::v1</name>
  <filename>v1.html</filename>
  <class kind="struct">a::v1::x</class>
  <class kind="struct">a::v1::y</class>
  <namespace>a::v1::w</namespace>
</compound>
<compound kind="namespace">
  <name>a::v1::w</name>
  <filename>w.html</filename>
  <class kind="struct">a::v1::w::y</class>
</compound>
<compound kind="struct">
  <name>a::v1::x</name>
  <filename>x.html</filename>
</compound>
<compound kind="struct">
  <name>a::v1::w::y</name>
  <filename>y.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("a::x") == "https://example.org/ref/x.html");
        BOOST_TEST(index.find("a::v1::w::y") ==
            "https://example.org/ref/y.html");
        BOOST_TEST(index.find("a::w::y") ==
            "https://example.org/ref/y.html");
        BOOST_TEST(index.find("a::v1::y") ==
            "https://example.org/ref/y.html");
        BOOST_TEST(index.find("a::y") == "https://example.org/ref/y.html");
    }

    /*  Overloads of one function are no ambiguity: `lib::run` and `lib::v2::run` both link to the first one. */
    void
    testOverloadsKeepTheirAlias()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="struct">lib::widget</class>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="struct">lib::v2::widget</class>
  <member kind="function">
    <type>void</type>
    <name>run</name>
    <anchorfile>v2.html</anchorfile>
    <anchor>first</anchor>
    <arglist>()</arglist>
  </member>
  <member kind="function">
    <type>void</type>
    <name>run</name>
    <anchorfile>v2.html</anchorfile>
    <anchor>second</anchor>
    <arglist>(int)</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::v2::widget</name>
  <filename>w.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::v2::run") ==
            "https://example.org/ref/v2.html#first");
        BOOST_TEST(index.find("lib::run") ==
            "https://example.org/ref/v2.html#first");
    }

    /*  A namespace listed with no compound of its own shows that the child holding it is inline. */
    void
    testInferenceFromHoistedNamespaceAlone()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <namespace>lib::detail</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <namespace>lib::v2::detail</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2::detail</name>
  <filename>detail.html</filename>
  <member kind="function">
    <type>void</type>
    <name>helper</name>
    <anchorfile>detail.html</anchorfile>
    <anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::detail") ==
            "https://example.org/ref/detail.html");
        BOOST_TEST(index.find("lib::detail::helper") ==
            "https://example.org/ref/detail.html#a");
    }

    /*  Every namespace of a chain of inline ones is stepped through, so the
        name resolves with any of them left out: `lib::leaf`,
        `lib::n1::leaf` and `lib::n1::n3::n5::n6::leaf` all link to
        `leaf.html`.
    */
    void
    testManyInlineNamespacesAreAllTransparent()
    {
        std::string const first = "lib";
        std::string xml = "<tagfile>\n";
        std::vector<std::string> names = {first};
        for (int i = 1; i <= 6; ++i)
        {
            names.push_back(names.back() + "::n" + std::to_string(i));
        }
        std::string const leaf = names.back() + "::leaf";
        for (std::size_t i = 0; i < names.size(); ++i)
        {
            xml += "<compound kind=\"namespace\">\n  <name>" + names[i] +
                "</name>\n  <filename>n" + std::to_string(i) +
                ".html</filename>\n";
            for (std::size_t j = i + 1; j < names.size(); ++j)
            {
                xml += "  <namespace>" + names[i] + "::n" +
                    std::to_string(j) + "</namespace>\n";
            }
            xml += "  <class kind=\"struct\">" + names[i] +
                "::leaf</class>\n</compound>\n";
        }
        xml += "<compound kind=\"struct\">\n  <name>" + leaf +
            "</name>\n  <filename>leaf.html</filename>\n</compound>\n"
            "</tagfile>\n";
        Loaded const index = read(xml);
        BOOST_TEST(index.find(leaf) == "https://example.org/ref/leaf.html");
        BOOST_TEST(index.find("lib::leaf") ==
            "https://example.org/ref/leaf.html");
        BOOST_TEST(index.find("lib::n1::leaf") ==
            "https://example.org/ref/leaf.html");
        BOOST_TEST(index.find("lib::n1::n3::n5::n6::leaf") ==
            "https://example.org/ref/leaf.html");
    }

    /*  The usual versioning shape: an old namespace holds a `widget` as
        the inline one does, and the inline one holds more. Only `v2` is
        inline, so `lib::widget` links to it and `old_draw` gets no alias.
    */
    void
    testSiblingHoldingSubsetIsNotInline()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::widget</class>
  <class kind="class">lib::gadget</class>
  <namespace>lib::v1</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v1</name>
  <filename>v1.html</filename>
  <class kind="class">lib::v1::widget</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::widget</class>
  <class kind="class">lib::v2::gadget</class>
</compound>
<compound kind="class">
  <name>lib::v1::widget</name>
  <filename>w1.html</filename>
  <member kind="function">
    <type>void</type>
    <name>old_draw</name>
    <anchorfile>w1.html</anchorfile>
    <anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
</compound>
<compound kind="class">
  <name>lib::v2::gadget</name>
  <filename>g2.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::widget") ==
            "https://example.org/ref/w2.html");
        BOOST_TEST(index.find("lib::gadget") ==
            "https://example.org/ref/g2.html");
        BOOST_TEST(!index.find("lib::widget::old_draw"));
    }

    /*  Two siblings that hold the same names cannot be told apart, so neither is inline.

        `lib::widget` is not found.
    */
    void
    testSiblingsHoldingTheSameAreNotInline()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::widget</class>
  <namespace>lib::v1</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v1</name>
  <filename>v1.html</filename>
  <class kind="class">lib::v1::widget</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::widget</class>
</compound>
<compound kind="class">
  <name>lib::v1::widget</name>
  <filename>w1.html</filename>
</compound>
<compound kind="class">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::v2::widget"));
        BOOST_TEST(!index.find("lib::widget"));
    }

    /*  The inline namespace is stepped through in the scope of a name, but
        not inside the type a conversion operator names: both
        `lib::v2::gadget::operator lib::v2::handle` and
        `lib::gadget::operator lib::v2::handle` link to `g.html#conv`.
    */
    void
    testConversionOperatorInInlineNamespace()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::gadget</class>
  <class kind="class">lib::handle</class>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::gadget</class>
  <class kind="class">lib::v2::handle</class>
</compound>
<compound kind="class">
  <name>lib::v2::gadget</name>
  <filename>g.html</filename>
  <member kind="function">
    <type></type>
    <name>operator lib::v2::handle</name>
    <anchorfile>g.html</anchorfile>
    <anchor>conv</anchor>
    <arglist>() const</arglist>
  </member>
</compound>
<compound kind="class">
  <name>lib::v2::handle</name>
  <filename>h.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::v2::gadget::operator lib::v2::handle") ==
            "https://example.org/ref/g.html#conv");
        BOOST_TEST(index.find("lib::gadget::operator lib::v2::handle") ==
            "https://example.org/ref/g.html#conv");
    }

    /*  A namespace another header opened has a compound of its own, so it is no evidence.

        Nothing then tells the old `v1` from `v2`, so `lib::widget` gets no
        link rather than a maybe wrong one.
    */
    void
    testNamespaceOpenedInAnotherHeader()
    {
        Loaded const index = read(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::widget</class>
  <namespace>lib::detail</namespace>
  <namespace>lib::v1</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::detail</name>
  <filename>detail.html</filename>
  <class kind="struct">lib::detail::extra</class>
</compound>
<compound kind="namespace">
  <name>lib::v1</name>
  <filename>v1.html</filename>
  <class kind="class">lib::v1::widget</class>
</compound>
<compound kind="class">
  <name>lib::v1::widget</name>
  <filename>w1.html</filename>
  <member kind="function">
    <type>void</type>
    <name>old_draw</name>
    <anchorfile>w1.html</anchorfile>
    <anchor>old</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::widget</class>
  <namespace>lib::v2::detail</namespace>
</compound>
<compound kind="class">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
  <member kind="function">
    <type>void</type>
    <name>draw</name>
    <anchorfile>w2.html</anchorfile>
    <anchor>draw</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::v2::detail</name>
  <filename>v2detail.html</filename>
  <class kind="struct">lib::v2::detail::core</class>
</compound>
</tagfile>
)");
        BOOST_TEST(!index.find("lib::widget"));
        BOOST_TEST(!index.find("lib::widget::draw"));
        BOOST_TEST(!index.find("lib::widget::old_draw"));
    }

    /*  The old `v1` has the nested `detail`, which decides nothing, so `lib::widget` does not link to `v1`. */
    void
    testOldVersionWithDetailDoesNotWin()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::widget</class>
  <namespace>lib::detail</namespace>
  <namespace>lib::v1</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::detail</name>
  <filename>detail.html</filename>
  <class kind="struct">lib::detail::extra</class>
</compound>
<compound kind="namespace">
  <name>lib::v1</name>
  <filename>v1.html</filename>
  <class kind="class">lib::v1::widget</class>
  <namespace>lib::v1::detail</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v1::detail</name>
  <filename>v1detail.html</filename>
  <class kind="struct">lib::v1::detail::core</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::widget</class>
</compound>
<compound kind="class">
  <name>lib::v1::widget</name>
  <filename>w1.html</filename>
</compound>
<compound kind="class">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::v1::widget"));
        BOOST_TEST(!index.find("lib::widget"));
    }

    /*  Without the old version namespace, `lib::v2` is inline.

        `lib` lists `lib::widget` with no compound of that name.
    */
    void
    testNamespaceOpenedInAnotherHeaderWithoutOldVersion()
    {
        Loaded const index = read(R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::widget</class>
  <namespace>lib::detail</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::detail</name>
  <filename>detail.html</filename>
  <class kind="struct">lib::detail::extra</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::widget</class>
  <namespace>lib::v2::detail</namespace>
</compound>
<compound kind="class">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
  <member kind="function">
    <type>void</type>
    <name>draw</name>
    <anchorfile>w2.html</anchorfile>
    <anchor>draw</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::v2::detail</name>
  <filename>v2detail.html</filename>
  <class kind="struct">lib::v2::detail::core</class>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::widget") ==
            "https://example.org/ref/w2.html");
        BOOST_TEST(index.find("lib::widget::draw") ==
            "https://example.org/ref/w2.html#draw");
    }

    /*  A name that is no reference names nothing, whatever its length: a
        class compound whose name has 255, 256 or 257 characters and
        ends in `::1` is read, and the name is not found, as in `ns::1`.
    */
    void
    testUnparsableNameOf256Characters()
    {
        for (std::size_t length: {255u, 256u, 257u})
        {
            std::string const name = std::string(length - 3, 'a') + "::1";
            Loaded const index = read(
                "<tagfile>\n<compound kind=\"class\">\n  <name>" + name +
                "</name>\n  <filename>long.html</filename>\n"
                "</compound>\n</tagfile>\n");
            BOOST_TEST(!index.find(name));
        }
    }

    /*  A namespace that holds only a nested `detail`, or only a function, is not taken for inline. */
    void
    testSiblingHoldingOnlyDetailIsNotInline()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <namespace>lib::detail</namespace>
  <namespace>lib::ext</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::detail</name>
  <filename>detail.html</filename>
  <class kind="struct">lib::detail::core</class>
</compound>
<compound kind="namespace">
  <name>lib::ext</name>
  <filename>ext.html</filename>
  <namespace>lib::ext::detail</namespace>
  <member kind="function">
    <type>void</type>
    <name>run</name>
    <anchorfile>ext.html</anchorfile>
    <anchor>ext</anchor>
    <arglist>(char const*)</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::ext::detail</name>
  <filename>extdetail.html</filename>
  <class kind="struct">lib::ext::detail::helper</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <member kind="function">
    <type>void</type>
    <name>run</name>
    <anchorfile>v2.html</anchorfile>
    <anchor>v2</anchor>
    <arglist>(int)</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::ext::run"));
        BOOST_TEST(!index.find("lib::run"));
        BOOST_TEST(!index.find("lib::detail::helper"));
    }

    /*  A namespace of literals that holds a nested `detail` and functions is not inline.

        Boost.Asio's `buffer_literals` is one.
    */
    void
    testLiteralsNamespaceWithOnlyDetailIsNotInline()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>asio</name>
  <filename>asio.html</filename>
  <namespace>asio::buffer_literals</namespace>
  <namespace>asio::detail</namespace>
</compound>
<compound kind="namespace">
  <name>asio::detail</name>
  <filename>detail.html</filename>
  <class kind="struct">asio::detail::impl</class>
</compound>
<compound kind="namespace">
  <name>asio::buffer_literals</name>
  <filename>lits.html</filename>
  <namespace>asio::buffer_literals::detail</namespace>
  <member kind="function">
    <type>void</type>
    <name>operator_x</name>
    <anchorfile>lits.html</anchorfile>
    <anchor>x</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>asio::buffer_literals::detail</name>
  <filename>litsdetail.html</filename>
  <class kind="struct">asio::buffer_literals::detail::chars</class>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("asio::buffer_literals::operator_x"));
        BOOST_TEST(!index.find("asio::operator_x"));
        BOOST_TEST(!index.find("asio::detail::chars"));
    }

    /*  A `v2` that clashes on `lib::detail` still supplies `widget`.

        So the old `v1` is not taken for it.
    */
    void
    testClashWithClassKeepsOldVersionOut()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="class">lib::widget</class>
  <class kind="class">lib::detail</class>
  <namespace>lib::v1</namespace>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="class">
  <name>lib::detail</name>
  <filename>cdetail.html</filename>
</compound>
<compound kind="namespace">
  <name>lib::v1</name>
  <filename>v1.html</filename>
  <class kind="class">lib::v1::widget</class>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="class">lib::v2::widget</class>
  <class kind="class">lib::v2::detail</class>
</compound>
<compound kind="class">
  <name>lib::v1::widget</name>
  <filename>w1.html</filename>
</compound>
<compound kind="class">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::v1::widget"));
        BOOST_TEST(index.find("lib::widget") !=
            std::optional<std::string>("https://example.org/ref/w1.html"));
    }

    /*  A member the tagfile really lists is not replaced by an alias:
        `lib` and the inline `lib::v2` both hold `run`, and each keeps
        its own `run`, while the hoisted `widget` comes from `v2`.
    */
    void
    testRealNameBeatsAlias()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="struct">lib::widget</class>
  <namespace>lib::v2</namespace>
  <member kind="function">
    <type>void</type>
    <name>run</name>
    <anchorfile>lib.html</anchorfile>
    <anchor>outer</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="struct">lib::v2::widget</class>
  <member kind="function">
    <type>void</type>
    <name>run</name>
    <anchorfile>v2.html</anchorfile>
    <anchor>inner</anchor>
    <arglist>()</arglist>
  </member>
</compound>
<compound kind="struct">
  <name>lib::v2::widget</name>
  <filename>w.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::run") ==
            "https://example.org/ref/lib.html#outer");
        BOOST_TEST(index.find("lib::v2::run") ==
            "https://example.org/ref/v2.html#inner");
        BOOST_TEST(index.find("lib::widget") ==
            "https://example.org/ref/w.html");
    }

    /*  A real compound beats an alias: `lib::gadget` keeps its own page, while `lib::widget` takes the hoisted one. */
    void
    testRealCompoundBeatsAlias()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <class kind="struct">lib::widget</class>
  <class kind="struct">lib::gadget</class>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <class kind="struct">lib::v2::widget</class>
</compound>
<compound kind="struct">
  <name>lib::v2::widget</name>
  <filename>w2.html</filename>
</compound>
<compound kind="struct">
  <name>lib::v2::gadget</name>
  <filename>g2.html</filename>
</compound>
<compound kind="struct">
  <name>lib::gadget</name>
  <filename>g.html</filename>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::widget") ==
            "https://example.org/ref/w2.html");
        BOOST_TEST(index.find("lib::gadget") ==
            "https://example.org/ref/g.html");
    }

    /*  An inline namespace with no class or namespace cannot be detected, so no `lib::run` alias is made. */
    void
    testFunctionOnlyInlineNamespaceIsNotDetected()
    {
        Loaded const index = read(
            R"(<tagfile>
<compound kind="namespace">
  <name>lib</name>
  <filename>lib.html</filename>
  <namespace>lib::v2</namespace>
</compound>
<compound kind="namespace">
  <name>lib::v2</name>
  <filename>v2.html</filename>
  <member kind="function">
    <type>void</type>
    <name>run</name>
    <anchorfile>v2.html</anchorfile>
    <anchor>a</anchor>
    <arglist>()</arglist>
  </member>
</compound>
</tagfile>
)");
        BOOST_TEST(index.find("lib::v2::run"));
        BOOST_TEST(!index.find("lib::run"));
    }

    /*  A path with no file behind it makes `TagfileIndex::insertFile` fail
        with an error that names the path it could not open.
    */
    void
    testMissingFile()
    {
        Loaded index;
        std::string_view const path = "no/such/dir/missing.tag.xml";
        Expected<void> const result = index.files.insertFile(path, baseUrl_);
        BOOST_TEST(!result.has_value());
        BOOST_TEST(result.error().reason().find(path) !=
            std::string::npos);
    }

    /*  Run the tests of the suite. */
    void
    run()
    {
        testEmptyFile();
        testCompoundAndMember();
        testAnchorOnTheAnchorFile();
        testMemberWithoutAnchorFile();
        testEntriesWithoutAnAnchorFile();
        testEntities();
        testCharacterReferences();
        testBaseUrlSlash();
        testNonUrlPrefixIsUsedAsWritten();
        testUnknownElementsAreSkipped();
        testEnumerators();
        testFileCompound();
        testParameterListInName();
        testNonScopeCompounds();
        testRejectsWhatItCannotRead();
        testEnumValues();
        testContentAfterTheRoot();
        testTruncatedFile();
        testDeclarationForms();
        testFirstTargetWins();
        testSpecializationHasItsOwnSymbol();
        testEmptyArgumentListSpecialization();
        testAnchorFileWithASchemeIsSkipped();
        testEmptyBaseUrlKeepsAnchorFilesRelative();
        testWhitespaceAroundAnchorFileAndAnchor();
        testTextNamesItsLine();
        testGlobalNamespaceMembers();
        testConceptCompound();
        testInlineNamespaceHoistedClass();
        testInlineNamespaceMemberFunction();
        testInlineNamespaceItself();
        testDetailIsNotStripped();
        testPlainNamespacesGetNoAliases();
        testNestedInlineNamespaces();
        testAmbiguousAliasIsDropped();
        testSiblingVersionNamespaceIsNotInline();
        testSiblingWithSameDetailNamespaceIsNotInline();
        testSiblingHoldingSubsetIsNotInline();
        testSiblingsCoveringEachOtherAreNotInline();
        testNamespaceOpenedInAnotherHeader();
        testUnparsableNameOf256Characters();
        testSiblingHoldingOnlyDetailIsNotInline();
        testLiteralsNamespaceWithOnlyDetailIsNotInline();
        testClashWithClassKeepsOldVersionOut();
        testNamespaceOpenedInAnotherHeaderWithoutOldVersion();
        testOldVersionWithDetailDoesNotWin();
        testSiblingsHoldingTheSameAreNotInline();
        testConversionOperatorInInlineNamespace();
        testTwoInlineNamespacesInOneKey();
        testOverloadsKeepTheirAlias();
        testInferenceFromHoistedNamespaceAlone();
        testManyInlineNamespacesAreAllTransparent();
        testRealNameBeatsAlias();
        testRealCompoundBeatsAlias();
        testFunctionOnlyInlineNamespaceIsNotDetected();
        testMissingFile();
    }
};

TEST_SUITE(
    TagfileIndexAddTest,
    "clang.mrdocs.detail.Corpus.TagfileIndex.add");

} // mrdocs
