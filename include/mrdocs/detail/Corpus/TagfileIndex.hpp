//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_DETAIL_CORPUS_TAGFILEINDEX_HPP
#define MRDOCS_API_DETAIL_CORPUS_TAGFILEINDEX_HPP

#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Support/Error/Expected.hpp>
#include <mrdocs/Support/TypeTraits/Concepts.hpp>
#include <mrdocs/detail/Corpus/FunctionSignature.hpp>
#include <mrdocs/detail/Corpus/VisibleMembersView.hpp>
#include <mrdocs/detail/Corpus/TemplateSignature.hpp>
#include <mrdocs/detail/Corpus/IndexedVector.hpp>
#include <mrdocs/detail/Corpus/StringPool.hpp>
#include <mrdocs/detail/Corpus/TagfileEntry.hpp>
#include <mrdocs/detail/Corpus/NodeAndText.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mrdocs {
class Config;
namespace report { class Reporter; }
} // mrdocs

namespace mrdocs::detail::tagfile {

// Defined in src/mrdocs/detail/Corpus/TagfileIndex/TagfileParser.hpp
struct TagfileCompound;
struct TagfileMember;
enum class TagfileCompoundDetail;

/*  Read the private state of a `TagfileIndex` in its unit test, where alone it is defined.
*/
struct TagfileIndexTestAccess;

/*  The symbols that other documentation sets document.

    # Example
    The running example of the docs of this class is one tagfile, held in
    `tagfile` as text:

    @code{.xml}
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
      </member>
      <member kind="enumeration">
        <name>mode</name>
        <anchorfile>lib.html</anchorfile><anchor>e2</anchor>
      </member>
      <member kind="enumvalue">
        <name>slow</name>
        <anchorfile>lib.html</anchorfile><anchor>e2a1</anchor>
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
      <base>middle</base>
    </compound>
    <compound kind="class">
      <name>lib::middle</name>
      <filename>middle.html</filename>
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
    @endcode

    One call adds it to an index, and `findByQualifiedName` of
    `src/mrdocs/detail/Corpus/Lookup.hpp` finds the entry of a name:
    @code{.cpp}
    TagfileIndex index;
    Expected<void> const added = index.insert(tagfile, "https://lib.example/");
    std::size_t const count = index.size();
    assert(count == 11);
    std::string_view const reference = "lib::widget::m()";
    Optional<EntryIndex> const member = findByQualifiedName(index, reference);
    assert(member == EntryIndex{7});
    @endcode

    The index holds these entries:
    @code{.txt}
    entries_            kind         parent
    0  (global)         Namespace    none
    1  lib              Namespace    0
    2  lib::f           Function     1
    3  lib::widget_td   Typedef      1
    4  lib::mode        Enum         1
    5  lib::mode::slow  EnumConstant 4
    6  lib::widget      Record       1
    7  lib::widget::m   Function     6
    8  lib::derived     Record       1
    9  lib::middle      Record       1
    10 lib::box         Record       1
    11 lib::box<int>    Record       1
    @endcode

    The lookup of `lib::widget::m()` steps into entry 1 for `lib`, entry 6
    for `widget` and reads the member `m` there.

    The members of the namespace compound are read before the class
    compounds, so `lib::widget_td`, `lib::mode` and `lib::mode::slow`
    come before `lib::widget`. In the docs of the members below, `index` is
    this index, unless an example shows a tagfile of its own.

    # Contents of an entry
    The index keeps one slim entry for each symbol: its name, kind, scope
    and anchor file, with the strings shared in a pool. What an entry says
    about others stays as the text the tagfile writes, such as the
    parameters `(int x)` of a function, the `<type>std::string</type>` of an
    alias, the `<base>middle</base>` of a class or the ` int ` of
    `lib::box< int >`. A project uses few of the entries of a tagfile, so
    the text is parsed by the lookup that reads it, and only the name of an
    operator, a conversion or a function with template arguments is parsed
    on insertion, to put the entry under the name a lookup searches.

    # Adding tagfiles
    The index is complete after each tagfile, and takes another one at any
    time: an entry joins the members of its scope and nothing else depends
    on it. The base `middle` of `lib::derived`, which the tagfile above lists
    before `lib::middle`, is found by a lookup made after both.

    The tagfiles are merged into one tree: a namespace or a class that two
    of them list is a single entry that has the members of both, and an entry
    one lists that an earlier one listed with the same declarator text is
    left out, so the earlier tagfile wins.

    # Tree layout
    The tree is held in `entries_`, in the order the entries were added,
    and an entry names the ones it relates to by position, not by pointer:
    `TagfileEntry::parent` names the entry of the scope, and
    `members_` lists the members of each scope sorted by
    `(name, isSpecialization, position)`. An insertion appends an entry and
    puts its position in the list of its scope, so a position stays the
    entry it names for the life of the index, and moving the index moves the
    containers without fixing anything.

    An inline namespace and an unscoped enumeration are members like any
    other. The flags and the kind of their entry say that a lookup of the
    scope looks through them, and a flag of the scope that it has one.

    # Lookups
    This index can be used as a source of the lookup algorithm of
    `src/mrdocs/detail/Corpus/Lookup.hpp`, which reads it through the
    public members its `LookupSource` concept requires, with the position of
    an entry as its node. A walk in it never reaches the corpus: a base class or an
    alias target the tagfiles do not list names nothing.
    `Corpus::tagfileIndex_` holds the one that read the `input-tagfiles`
    and the bundled cppreference tagfile. Reading is thread safe.

    # Memory
    Most design decisions related to this index have in mind the necessity
    to keep the memory footprint as low as possible for tagfiles, since
    saving memory is their main purpose.
*/
class TagfileIndex
{
    friend struct TagfileIndexTestAccess;

    /*  One enumeration a compound lists, with the anchor of its enumerators.

        Doxygen writes the enumerators of an unscoped enumeration as members of
        the scope, with no element that names the enumeration. The anchor tells
        it: `slow`, at `e2a1`, belongs to `mode`, at `e2`, in the same file.
    */
    struct EnumAnchor;

    // The tree

    /*  The entries of the index, the first being the global namespace.

        # Example
        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <member kind="function"><name>f</name>...</member>
        </compound>
        <compound kind="class">
          <name>lib::widget</name>
          <member kind="function"><name>m</name>...</member>
        </compound>
        @endcode

        @code{.txt}
        entries_          name      kind       parent
        0  (global)       ""        Namespace  none
        1  lib            "lib"     Namespace  0
        2  lib::f         "f"       Function   1
        ...
        6  lib::widget    "widget"  Record     1
        7  lib::widget::m "m"       Function   6
        @endcode

        The entries are in the order they were added, and every
        other table names an entry by its position here. It is kept as a
        vector because a position never changes once the entry is added,
        so the tree needs no pointer and `insert(EntryIndex)` updates the
        tables in place.
    */
    IndexedVector<EntryIndex, TagfileEntry> entries_ = []
    {
        // A new index lists the global namespace, a namespace with no
        // parent and the empty name
        IndexedVector<EntryIndex, TagfileEntry> entries;
        TagfileEntry& global = entries.emplace_back();
        global.kind = SymbolKind::Namespace;
        return entries;
    }();

    /*  The members of each scope, sorted by name.

        # Example
        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <member kind="function"><name>f</name>...</member>
          <member kind="typedef"><type>widget</type><name>widget_td</name>...</member>
          <member kind="enumeration"><name>mode</name>...</member>
          <member kind="enumvalue"><name>slow</name>...</member>
        </compound>
        <compound kind="class"><name>lib::widget</name>...</compound>
        ...
        <compound kind="class"><name>lib::box&lt; int &gt;</name>...</compound>
        @endcode

        @code{.txt}
        members_
        entry 0: 1
        entry 1: 2, 3, 6, 4, 8, 9, 10, 11
        entry 4: 5
        entry 6: 7
        @endcode

        A list is sorted by `(name, isSpecialization, position)`, where the
        name is its `StringIndex`: the `<type>widget</type>` of
        `lib::widget_td` stored "widget" before "mode", so `lib::widget`
        (6) comes before `lib::mode` (4), and `lib::box<int>` (11) after
        `lib::box` (10). It is kept so `membersNamed` finds the members of
        one name in a scope with a binary search, which a later tagfile that
        adds a member to an existing scope could not keep contiguous in
        `entries_`.
    */
    std::unordered_map<EntryIndex, std::vector<EntryIndex>> members_;

    // The text read from the tagfiles

    /*  The base URL of each tagfile, in the order the tagfiles were added.

        # Example
        The tagfile is added with the base URL `https://lib.example/`:
        @code{.txt}
        baseUrls_
        0: "https://lib.example/"
        @endcode

        `index.url(EntryIndex{7})` joins it with `widget.html#m`, which gives
        `https://lib.example/widget.html#m`.

        `TagfileEntry::baseUrlIndex` is a position here. It is kept as one
        string per tagfile, so an entry holds a byte rather than its own
        copy of the URL.
    */
    std::vector<std::string> baseUrls_;

    // The strings

    /*  The names, anchor files, anchors and declaration texts of the entries, each stored once.

        # Example
        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <filename>lib.html</filename>
          <member kind="function">
            <type>void</type><name>f</name>
            <anchorfile>lib.html</anchorfile><anchor>f</anchor>
            <arglist>(int x)</arglist>
          </member>
          ...
        </compound>
        @endcode

        @code{.txt}
        strings_
        0: ""   1: "lib"   2: "lib.html"   3: "f"   4: "f(int x)"
        5: "widget_td"   6: "widget"   7: "mode"   ...
        @endcode

        The name `f` and the anchor `f` take the same position 3, and every
        member of `lib` takes position 2 for `lib.html`. It is kept because
        a tagfile writes the same names and files many times, so the pool
        is most of the memory the index saves over holding the tagfile
        text.
    */
    StringPool strings_ = []
    {
        // The empty string is string 0, the name of the global namespace
        StringPool strings;
        strings.insert("");
        return strings;
    }();

    // The texts the entries write, which a lookup parses

    /*  The declarator of each function entry that writes more than a name.

        # Example
        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <member kind="function">
            <name>f</name><arglist>(int x)</arglist>...
          </member>
        </compound>
        @endcode

        @code{.txt}
        entries_            functionTexts_
        2  lib::f           entry 2: "f(int x)"
        @endcode

        The text is the name with the parameters and qualifiers the
        `<arglist>` writes, as its position in `strings_`. A function with
        an empty `<arglist>` has no key, and its declarator is its name.

        `insertFunction` fills it, `listed` compares it to tell two
        overloads apart, and `function` and `templ` parse it through
        `declaratorText`.
    */
    std::unordered_map<EntryIndex, StringIndex> functionTexts_;

    /*  The `<templarg>` texts of each record and concept entry that writes one, in written order.

        # Example
        @code{.xml}
        <compound kind="class">
          <name>lib::box</name>
          <templarg>class T</templarg>
        </compound>
        <compound kind="class">
          <name>lib::box&lt; int &gt;</name>
        </compound>
        @endcode

        @code{.txt}
        entries_            templateParameterTexts_
        10 lib::box         entry 10: "class T"
        11 lib::box<int>    (no key)
        @endcode

        `<templarg>` is the name Doxygen gives a template parameter, so
        `lib::box` keeps the one trimmed text `class T`, as its position in
        `strings_`, and an entry that writes no `<templarg>` has no key.

        This member is the text as the XML writes it, since what it means
        depends on other entries. For instance, a first tagfile lists a
        typedef and a class with a parameter of that type:
        @code{.xml}
        <compound kind="file">
          <name>types.hpp</name>
          <filename>types_8hpp.html</filename>
          <member kind="typedef">
            <type>int</type><name>integral_like</name>
            <anchorfile>types_8hpp.html</anchorfile><anchor>il</anchor>
          </member>
        </compound>
        <compound kind="class">
          <name>lib::box</name>
          <filename>box.html</filename>
          <templarg>integral_like V</templarg>
        </compound>
        @endcode

        A later tagfile lists the concept:
        @code{.xml}
        <compound kind="concept">
          <name>lib::integral_like</name>
          <filename>integral_like.html</filename>
        </compound>
        @endcode

        `lib::integral_like` is closer to `lib::box` than
        `::integral_like`, so the name in the `<templarg>` stands for the
        concept, and `templ` reads the same text in another way:
        @code{.txt}
        templ(lib::box)         templateParameterTexts_  gives
        after the first file    "integral_like V"        V, not constrained
        after the second file   "integral_like V"        V, constrained
        @endcode

        `fillRecord` fills it, and `templ` parses it.
    */
    std::unordered_map<EntryIndex, std::vector<StringIndex>>
        templateParameterTexts_;

    /*  The text between `<` and `>` in the `<name>` of each record and concept entry that writes arguments.

        # Example
        @code{.xml}
        <compound kind="class">
          <name>lib::box&lt; int &gt;</name>
        </compound>
        @endcode

        @code{.txt}
        entries_            specializationArgumentTexts_
        10 lib::box         (no key)
        11 lib::box<int>    entry 11: " int "
        @endcode

        The text keeps the blanks the tagfile writes, as its position in
        `strings_`, and only an entry with `EntryFlags::specialization`
        has a key, so a primary template stores nothing.

        A pick of a specialization compares this text with the arguments
        a reference writes before it parses any, and `templ` parses it.
        `findScope` compares it to tell two specializations of one name
        apart. `createRecord` and `nameScope` fill it.
    */
    std::unordered_map<EntryIndex, StringIndex> specializationArgumentTexts_;

    /*  The `<base>` texts of each record entry that writes one, in written order.

        # Example
        @code{.xml}
        <compound kind="class">
          <name>lib::derived</name>
          <base>middle</base>
        </compound>
        @endcode

        @code{.txt}
        entries_            baseTexts_
        8  lib::derived     entry 8: "middle"
        9  lib::middle      (no key)
        @endcode

        Each text is trimmed and kept as its position in `strings_`, and a
        record that writes no `<base>` has no key. `fillRecord` fills it,
        and `bases` returns it, through `baseTextsOf`, for a lookup to find
        what each name stands for.
    */
    std::unordered_map<EntryIndex, std::vector<StringIndex>> baseTexts_;

    /*  The `<type>` text of each typedef entry that writes one.

        # Example
        @code{.xml}
        <member kind="typedef">
          <type>widget</type><name>widget_td</name>...
        </member>
        @endcode

        @code{.txt}
        entries_            targetTexts_
        3  lib::widget_td   entry 3: "widget"
        @endcode

        The text is trimmed and kept as its position in `strings_`, and a
        typedef with an empty `<type>` has no key. `insertMembers` fills it,
        `aliasTarget` returns it, and `aliasedType` parses it.
    */
    std::unordered_map<EntryIndex, StringIndex> targetTexts_;

public:
    // The node of the lookup over a tagfile: the position of an entry, or
    // nothing. The entry of `lib::widget` is a node, and so is the entry of
    // the global namespace, which `global` returns.
    using Node = Optional<EntryIndex>;

    /*  The name of a component in the form the lists of the index are searched by.

        A walk of many scopes thus finds the name in the pool once. A
        conversion such as `operator bool` has `isConversion` and no name.
    */
    struct SearchedName
    {
        // The position of the name in `strings_`, or nothing when no entry
        // has the name: the position of `f` for `lib::widget::f`
        Optional<StringIndex> name;
        // Whether the component is a conversion type, such as
        // `operator bool`
        bool isConversion = false;
    };

    /*  The members `visibleMembers` returns, read from the lists of `members_` one at a time.

        It refers to the index and copies none of its lists. For `lib::g` with
        `inline namespace v1 { void g(); }` in `lib`, it gives `lib::g` and
        then `lib::v1::g`.
    */
    using VisibleMembersView =
        mrdocs::detail::VisibleMembersView<TagfileIndex>;

    /** Add a tagfile to the index, with every entry it lists.

        # Example
        This tagfile lists the namespace `lib`, the typedef `lib::handle`
        and the class `lib::widget`, and one call adds the three entries:
        @code{.cpp}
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
        TagfileIndex index;
        Expected<void> const added = index.insert(tagfile, "https://a.example/");
        bool const ok = added.has_value();
        assert(ok);
        std::size_t const count = index.size();
        assert(count == 3);
        Optional<EntryIndex> const found = findByQualifiedName(index, "lib::handle");
        std::optional<std::string> const url = index.url(*found);
        assert(url == "https://a.example/lib.html#handle");
        @endcode

        The text is read twice: the first reading gives the names of the
        compounds, which tell the kind of each scope (record or concept)
        and which namespaces are inline, and checks every element the
        second reading reads; the second gives the members, which become
        entries of the index. An entry an earlier tagfile listed with the
        same declarator text is left out, so the earlier tagfile wins, and
        the base URL is appended to the list of base URLs, at the position the
        entries of this tagfile then name. The index can take more tagfiles
        at any time.

        After the call, a lookup answers as if every tagfile added so far
        were read at once, in the order they were added.

        At most 255 tagfiles can be added, so that the position of each fits
        in the byte `TagfileEntry::baseUrlIndex` keeps for it.

        The first reading is what tells that a namespace is inline: without
        it, a name the outer namespace lists, such as `lib::gadget` for
        `lib::v2::gadget`, would find nothing.

        @param contents The whole content of the tagfile.
        @param baseUrl The base URL of the documentation set the tagfile
        describes: the URL or the path that set is published at, which
        `normalizeBaseUrl` normalizes and the relative reference of every
        entry is resolved against.
        @return Nothing, or an error when the contents are malformed
        (naming the line), or when 255 tagfiles were already added. A call
        that fails adds nothing, since both errors are found before the
        first entry is added, and the index answers as before the call.

        # Complexity
        Expected O(t + b + e * (k + r)), for the length t of `contents`, the
        length b of `baseUrl` and the e entries added to scopes of up to k
        members, up to r of them with one name:

        - The text is parsed twice, and each name, anchor file, anchor and
          type text is hashed into the pool of the index: O(t).
        - Each entry is put at its sorted place in the list of its scope,
          which moves up to k positions of 4 bytes: O(k).
        - Each member is compared with the ones of the scope with its name,
          to leave out the ones already listed: O(r).

        The comparisons are what a large tagfile pays for: 16,000 overloads
        of one name take about ten times as long as 16,000 functions with
        names of their own. When every text hashes to the same bucket, each
        text also costs O(s) for the s strings of the pool.
    */
    Expected<void>
    insert(std::string_view contents, std::string_view baseUrl);

    /** Add the entries a tagfile lists, reading it from a file.

        The whole file is read and given to `insert`. An error names the file
        in its reason, such as a file that cannot be read.

        @param path The path of the tagfile.
        @param baseUrl As for `insert`.
        @return Nothing, or an error. A call that fails adds nothing.
    */
    Expected<void>
    insertFile(std::string_view path, std::string_view baseUrl);

    /** Return the number of entries, without the global namespace.
    */
    std::size_t
    size() const noexcept;

    /** Return the URL where an entry is documented.

        It is the base URL of the tagfile the entry came from and the anchor
        file and anchor of the entry, percent-encoded, such as
        `https://lib.example/widget.html#m`. Nothing is returned when no
        tagfile wrote an anchor file for the entry.
    */
    std::optional<std::string>
    url(EntryIndex entry) const;

    /*  Release the spare capacity of the tables of the index.

        The tables grow one entry at a time, and the index lives as long as
        the corpus. The call changes no read.
    */
    void
    shrink_to_fit();

    // The members the `LookupSource` concept requires

    /*  Return the node of the global namespace, the entry at position 0.
    */
    Node
    global() const noexcept;

    /*  Return the members a component names in a scope, its inline namespaces and unscoped enums included.

        The members of the scope come first, then those of each transparent
        member, so `g` in `lib` gives `lib::g` and then `lib::v1::g`.
        Inherited members are not included. A walk of s scopes with up to k
        members each is O(s * k), and a scope with no transparent member costs
        O(log k).

        @return The members, empty for an empty node.
    */
    VisibleMembersView
    visibleMembers(Node scope, ParsedRefComponent const& component) const;

    /*  Return the scope an entry is listed in, or nothing for the global namespace.
    */
    Node
    parent(Node node) const noexcept;

    /*  Return the kind of an entry, as the symbol kind that stands for it.

        A compound `struct` or `class` is `SymbolKind::Record`, a member
        `typedef` is `SymbolKind::Typedef`, and an empty node is
        `SymbolKind::Namespace`.
    */
    SymbolKind
    kind(Node node) const noexcept;

    /*  Return the name of an entry, without qualification and without template arguments.
    */
    std::string_view
    name(Node node) const noexcept;

    /*  Return the base classes of a record entry, as its tagfile writes them.

        Each name has no node: the lookup that reads the base finds what it
        stands for. The view reads the texts of the index, so it is valid
        until the next insertion.
    */
    range_of<NodeAndText<Node>> auto
    bases(Node const record) const
    {
        return baseTextsOf(record) | std::views::transform(
            [this](StringIndex const text) -> NodeAndText<Node>
            {
                return {
                    .node = {},
                    .text = std::string(str(text)),
                    .lookupFirst = true};
            });
    }

    /*  Return the name an alias entry stands for, as its tagfile writes it.

        It is empty for a type that is not the name of a symbol, such as the
        `int *` of a typedef, since a lookup has nothing to step into.
    */
    NodeAndText<Node>
    aliasTarget(Node alias) const;

    /*  Return the type a typedef entry stands for, or nothing.
    */
    Optional<Polymorphic<Type>>
    aliasedType(Node node) const;

    /*  Return what a lookup reads of the function an entry is.

        The signature owns the parse of the declarator, so it is valid
        after the index changes. An entry with a text that does not parse is
        a function with no parameters.

        @param node The node of the entry.
        @return The signature, empty for an entry of another kind.

        # Complexity
        O(L) for the length L of the declarator, which is parsed.
    */
    FunctionSignature
    function(Node node) const;

    /*  Return what a lookup reads of the template an entry is.

        A record is a template when it writes a `<templarg>` or arguments,
        or when its scope lists a specialization of it: a tagfile may list
        `lib::box` with no `<templarg>`, and `lib::box<int>` tells that it is
        a template. A parameter `Shape T` is constrained when `Shape` is a
        concept where the entry is listed.

        The signature owns the arguments and the parameters it parsed, so
        it is valid after the index changes.

        @param node The node of the entry.
        @return The signature, empty for an entry that is no template.

        # Complexity
        O(L) for the length L of the texts, which are parsed, plus one
        `namesConcept` for each parameter that starts with a name.
    */
    TemplateSignature
    templ(Node node) const;

    /*  Return the text of the template arguments an entry is written with, or an empty text.

        It is ` int ` for `lib::box< int >`, so a pick among thousands of
        specializations parses only the one written with the same text. The
        view is valid until the next insertion.
    */
    std::string_view
    argumentsText(Node node) const;

    // The steps the `VisibleMembersSource` concept requires

    /*  Return the members directly in a scope that a component can match.

        A name gives the members with that name. A conversion type gives all
        the members, since conversion functions to different types are not
        next to each other in the list.
    */
    std::span<EntryIndex const>
    directMembers(Node scope, SearchedName const& searched) const noexcept;

    /*  Return the node of a direct member, or nothing for an entry the name does not find.

        Only a conversion type gives nothing, since `directMembers` gives every
        member of the scope for it.
    */
    Node
    matching(EntryIndex entry, SearchedName const& searched) const noexcept;

    /*  Return the transparent member a scope lists after another, or the first one.

        For `lib` with the inline namespaces `v1` and `v2`, an empty
        `previous` gives `v1`, then `v1` gives `v2`, and `v2` gives nothing.
        Going through them all reads each entry once.

        @param previous A transparent member of the scope, or nothing for
        the first one.
    */
    Node
    nextTransparent(Node scope, Node previous) const noexcept;

private:
    /*  Return the text of a string of the index.

        The `name` of the entry of `std::vector::push_back` gives
        `push_back`.
    */
    std::string_view
    str(StringIndex id) const noexcept
    {
        return strings_.str(id);
    }

    /*  Return the name of an entry, without template arguments.

        The name of the entry of `std::vector::push_back` is `push_back`.
    */
    std::string_view
    nameOf(TagfileEntry const& entry) const noexcept
    {
        return str(entry.name);
    }

    /*  Return the position of a string in `strings_`.

        Nothing is returned when no entry text is that string. In the
        running example, "widget" is at position 6, the name of
        `lib::widget`, and "gadget" gives nothing.

        # Complexity
        Expected constant in the number of strings m: one hash lookup in the
        set of the pool. Worst case linear in m, when every stored string
        hashes to the same bucket.
    */
    Optional<StringIndex>
    findString(std::string_view text) const
    {
        return strings_.find(text);
    }

    /*  Return the declarator of a function entry: its name, parameters and qualifiers.

        It is `f(int x)` for a function with an `<arglist>`, and the name
        alone for one without.
    */
    std::string_view
    declaratorText(EntryIndex entry) const;

    /*  Return the `<base>` texts of a record entry, as positions in `strings_`.
    */
    std::span<StringIndex const>
    baseTextsOf(Node record) const noexcept;

    /*  Return the positions of the members of an entry, sorted by name.
    */
    std::span<EntryIndex const>
    membersOf(EntryIndex entry) const noexcept;

    /*  Return the positions of the members of an entry named `name`.

        It is one binary search, since the list is sorted by the position of
        the name in `strings_`.
    */
    std::span<EntryIndex const>
    membersNamed(EntryIndex entry, StringIndex name) const noexcept;

    /*  Return the name of a component in the form the lists are searched by.

        The name is looked up in `strings_` once for all the scopes of a walk.
    */
    SearchedName
    searchedName(ParsedRefComponent const& component) const;

    /*  Return whether a name written in a scope is a concept.

        The name is looked up in the scope and then in each scope around it,
        up to the global namespace. The first scope that lists it as a
        concept gives true, and as a class, an enumeration or an alias,
        false. A name no tagfile lists gives nothing.

        # Complexity
        O(d * k * log n) in the number of entries n, for a name of k
        components looked up from each of d scopes out to the global
        namespace: each component costs a hash lookup in `strings_` and a
        binary search among the members of a scope.
    */
    std::optional<bool>
    namesConcept(std::string_view name, EntryIndex scope) const;

    // Turning the compounds of a tagfile into entries: `insert` calls the
    // members below for each compound

    /*  Return whether a scope already lists a member of a name and kind, which keeps the first of two equal ones.

        A function also needs the same declarator text: `f(int x)` from a
        second tagfile is left out, and `f(int y)` is added.

        @param text The declarator text of a function, empty for any other
        kind.
    */
    bool
    listed(
        EntryIndex scope,
        SymbolKind kind,
        StringIndex name,
        std::string_view text = {}) const;

    /*  Put one entry of a tagfile into the lists of its scope.

        Doing it as each entry is added keeps the index complete after every
        call, with no pass left for the end.

        @pre `entry` is in no list of `members_`.
    */
    void
    insert(EntryIndex entry);

    /*  Append an entry with a parent, a kind, a name and flags, and return its position.

        A lookup finds it only after `insert(EntryIndex)`.
    */
    EntryIndex
    insertEntry(
        EntryIndex parent,
        SymbolKind kind,
        std::string_view name,
        EntryFlags flags = EntryFlags{});

    /*  Store the anchor file and anchor of an entry, with the position of the base URL of its tagfile.

        Nothing changes when the entry already has an anchor file, so the
        first tagfile wins, or when `isUsableAnchorFile` rejects the file,
        such as "javascript:alert(1)".
    */
    void
    setRelativeReference(
        EntryIndex id,
        std::string_view anchorFile,
        std::string_view anchor,
        std::uint8_t baseUrlIndex);

    /*  Return the entry of the scope a qualified name spells, or nothing when the tagfiles list none.

        With it, a compound that two tagfiles list finds the entry the first
        one added. `lib::box< int >` gives the entry of that specialization,
        not of `box`.

        @param key The qualified name, as the tagfile writes it.
    */
    Optional<EntryIndex>
    findScope(std::string_view key) const;

    /*  Add the entry of the namespace a qualified name spells, with `EntryFlags::inferredNamespace`.

        With the compound `lib::thing::inner` alone, it adds `lib` and
        `lib::thing` so they can hold members. `nameScope` clears the flag
        when a compound names the scope.

        @param compoundKinds The kind of each class or concept compound of
        the tagfile being read, by name.
    */
    EntryIndex
    createNamespace(
        std::string_view key,
        std::unordered_map<std::string, SymbolKind> const& compoundKinds);

    /*  Add the entry of the record or the concept a qualified name spells.

        It takes the name without arguments, so `lib::box< int >` is `box`,
        flagged as a specialization with ` int ` stored beside it. A record
        must be one before its members are read: a namespace would never get
        bases or template data.

        @param kind `SymbolKind::Record` or `SymbolKind::Concept`.
        @param compoundKinds The kind of each class or concept compound of
        the tagfile being read, by name.
    */
    EntryIndex
    createRecord(
        std::string_view key,
        SymbolKind kind,
        std::unordered_map<std::string, SymbolKind> const& compoundKinds);

    /*  Return the entry of the scope a qualified name spells, adding it when the tagfiles list none yet.

        A scope that two tagfiles write thus has one entry. A new name is a
        record or a concept when `compoundKinds` lists it, and a namespace
        otherwise.

        @param compoundKinds The kind of each class or concept compound of
        the tagfile being read, by name.
    */
    EntryIndex
    ensureScope(
        std::string_view key,
        std::unordered_map<std::string, SymbolKind> const& compoundKinds);

    /*  Clear `EntryFlags::inferredNamespace` from a compound entry, giving the namespace its compound kind.

        The answers of the index thus do not depend on the order of the
        tagfiles: `lib::thing`, first inferred from `lib::thing::inner`,
        becomes a record when a later compound says it is a class.

        @param scope The entry `ensureScope` returned for the compound.
        @param compoundKinds The kind of each class or concept compound of
        the tagfile being read, by name.
    */
    void
    nameScope(
        EntryIndex scope,
        std::string_view key,
        std::unordered_map<std::string, SymbolKind> const& compoundKinds);

    /*  Store the bases and template parameters a compound writes in the entry of a record or concept.

        It does nothing for another kind of entry, or for one an earlier
        compound already read, since the first tagfile wins.
    */
    void
    fillRecord(
        EntryIndex id,
        TagfileCompound const& compound);

    /*  Add the entry of a function member of a scope, unless an earlier tagfile listed the same declarator text.

        The declarator text is `f(int x)`. Only a name that is not plain, such
        as `<name>operator bool</name>`, is parsed.

        @param anchorFile The file `anchorFileOf` gives the member.
        @param baseUrlIndex The position of the tagfile in `baseUrls_`.
    */
    void
    insertFunction(
        EntryIndex scope,
        TagfileMember const& member,
        std::string const& anchorFile,
        std::uint8_t baseUrlIndex);

    /*  Add the entry of an enumeration member of a scope, with the enumerators it lists.

        One that lists its enumerators is scoped and flagged so: a lookup of
        `lib::widget::red` must not find the `red` of `lib::widget::color`.

        @param enums The enumerations of the compound read so far, which it
        extends.
        @param baseUrlIndex The position of the tagfile in `baseUrls_`.
    */
    void
    insertEnumeration(
        EntryIndex scope,
        TagfileCompound const& compound,
        TagfileMember const& member,
        std::vector<EnumAnchor>& enums,
        std::uint8_t baseUrlIndex);

    /*  Return the enumeration an unscoped enumerator belongs to, or the unnamed one of its scope.

        The owner has, in the same file, the longest anchor that starts the
        anchor of the enumerator: `slow`, at `e2a1`, belongs to `mode`, at
        `e2`. An enumerator that none claims goes to one unnamed enumeration
        of the scope.
    */
    EntryIndex
    enumerationOf(
        EntryIndex scope,
        TagfileCompound const& compound,
        TagfileMember const& member,
        std::vector<EnumAnchor> const& enums);

    /*  Add the entries of the members a compound lists to the entry of its scope.

        It reads the members in two loops, enumerators last, so each
        enumerator finds its enumeration.

        @param baseUrlIndex The position of the tagfile in `baseUrls_`.
    */
    void
    insertMembers(
        EntryIndex scope,
        TagfileCompound const& compound,
        std::uint8_t baseUrlIndex);

    /*  Add the entry of a compound and the entries of the members it lists.

        @param compoundKinds The kind of each class or concept compound of
        the tagfile being read, by name.
        @param baseUrlIndex The position of the tagfile in `baseUrls_`.
    */
    void
    insertCompound(
        TagfileCompound const& compound,
        std::unordered_map<std::string, SymbolKind> const& compoundKinds,
        std::uint8_t baseUrlIndex);
};

/** Read the tagfiles a configuration names into one index.

    The files of `input-tagfiles` go first, in the order they are written.
    With `use-cppreference-tagfile`, the cppreference tagfile in the addons
    goes last, so a tagfile of the user wins over it. When the addons have no
    such file, a warning says that nothing links to cppreference.com.

    # Example
    When `a.tag` and `b.tag` both list `lib::widget`, the index gives the
    page `a.tag` names:

    @code{.yaml}
    input-tagfiles:
      a.tag: https://a.example/
      b.tag: https://b.example/
    @endcode

    @param config The configuration.
    @param reporter Receives the warning and the time each file took.
    @return The index, or the error of the first tagfile that could not be
    read, which names the file.
*/
Expected<TagfileIndex>
loadTagfiles(Config const& config, report::Reporter& reporter);

} // mrdocs::detail::tagfile

#endif // MRDOCS_API_DETAIL_CORPUS_TAGFILEINDEX_HPP
