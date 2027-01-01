//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2024 Fernando Pelliccioni (fpelliccioni@gmail.com)
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_GENERATORS_HBS_TAGFILEWRITER_HPP
#define MRDOCS_LIB_GENERATORS_HBS_TAGFILEWRITER_HPP

#include <mrdocs/Generators/xml/XMLTags.hpp>
#include "HandlebarsURLGenerator.hpp"
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <concepts>
#include <fstream>
#include <string>
#include <unordered_set>


namespace mrdocs {

struct SimpleWriterTag {}; //Tag dispatch for simple writers

class jit_indenter;

/** A callback that accepts every concrete symbol type.

    A callback that names one kind, such as `[](NamespaceSymbol const&)`,
    does not satisfy it, so it is rejected where the walk is written.
*/
template<class F>
concept SymbolKindVisitor =
    []<class... Derived>(describe::list<Derived...>)
    {
        return (std::invocable<F&, typename Derived::type const&> && ...);
    }(describe::describe_derived<Symbol>{});

/** A writer which outputs Tagfiles.

    # Example
    @code{.cpp}
    namespace lib {
    struct base {};
    class widget : public base {
    public:
        enum class color { red, green };
        enum plain { one };
        using value_type = int;
        int data;
        struct nested {};
    };
    template<class T> struct box {};
    template<> struct box<int> {};
    struct counted : box<int> {};
    inline namespace v3 { struct late {}; }
    }
    namespace app { using lib::widget; }
    @endcode
    With `corpus` holding these declarations and `os` an output stream:
    @code{.cpp}
    hbs::HandlebarsURLGenerator const urls(corpus, config, "html");
    Expected<TagfileWriter> writer =
        TagfileWriter::create(corpus, config, urls, os);
    writer->build();
    @endcode
    The tagfile then has a compound for each namespace and class:
    @code{.xml}
    <compound kind="class">
      <name>lib::widget</name>
      <filename>lib/widget.html</filename>
      <base>lib::base</base>
      <class kind="struct">lib::widget::nested</class>
      ...
    </compound>
    @endcode
    The comments of the private members use this example.
*/
class TagfileWriter
{
    using os_ptr = std::unique_ptr<llvm::raw_fd_ostream>;

    Corpus const& corpus_;
    Config const& config_;
    hbs::HandlebarsURLGenerator const& urlGenerator_;
    llvm::raw_ostream& os_;
    xml::XMLTags tags_;
    std::string defaultFilename_;

public:
    /** Create a TagfileWriter instance.

        This overload provides a default filename for symbols. This is useful
        when generating a tagfile for single page output, as there's a single
        page to reference before the anchors. All symbols are references to
        the same file with different anchors.

        @param corpus The corpus to write.
        @param config The configuration of the generator.
        @param urlGenerator The URLs of the pages.
        @param os The output stream to write the tagfile to.
        @param defaultFilename The default filename to use for a symbol if none
        is provided. Typically, the relative path to a single page output file.
        This parameter is ignored in multipage mode.
        @return An Expected object containing the TagfileWriter instance or an error.
    */
    static
    Expected<TagfileWriter>
    create(
        Corpus const& corpus,
        Config const& config,
        hbs::HandlebarsURLGenerator const& urlGenerator,
        llvm::raw_ostream& os,
        std::string_view defaultFilename);

    /** Create a TagfileWriter instance without a reference to a default filename.

        This overload provides no default filename for symbols. This is useful
        when generating a tagfile for multipage output, as there's no single
        page to reference. All symbols are references to other files.

        @param corpus The corpus to write.
        @param config The configuration of the generator.
        @param urlGenerator The URLs of the pages.
        @param os The output stream to write the tagfile to.
        @return An Expected object containing the TagfileWriter instance or an error.
    */
    static
    Expected<TagfileWriter>
    create(
        Corpus const& corpus,
        Config const& config,
        hbs::HandlebarsURLGenerator const& urlGenerator,
        llvm::raw_ostream& os)
    {
        return create(corpus, config, urlGenerator, os, {});
    }

    /** Build the tagfile.

        This function builds the tagfile by initializing the output,
        traversing the global namespace of the corpus, and finalizing
        the output.
    */
    void
    build();

private:
    // ==================================================
    // Build
    // ==================================================
    void
    initialize();

    /*  Write one symbol that has a page of its own.

        A namespace is written with `writeNamespace`, a record or concept
        with `writeScope`, and a using-declaration of a class with
        `writeUsedRecord`. Every other symbol is written as a `<member>` by
        the scope that holds it, in `writeMembers`.
    */
    template<class T>
    requires std::derived_from<T, Symbol>
    void
    operator()(T const&);

    void
    finalize();

    // ==================================================
    // Write
    // ==================================================
    /*  Write the `<compound kind="namespace">` of a namespace.

        The compound holds `<name>`, `<filename>` and what `writeMembers`
        writes, and then the compounds of the symbols it holds. A namespace
        that holds nothing but non-inline namespaces gets no compound of its
        own.

        # Example
        @code{.cpp}
        namespace a { namespace b { struct c {}; } }
        @endcode
        There is no compound for `a`, and this is the one for `a::b`:
        @code{.xml}
        <compound kind="namespace">
          <name>a::b</name>
          <filename>a/b.html</filename>
          <class kind="struct">a::b::c</class>
        </compound>
        @endcode
    */
    void
    writeNamespace(NamespaceSymbol const&);

    /*  Write the `<compound>` of a record or a concept.

        The compounds of the records, concepts and using-declared classes
        nested in it follow.

        # Example
        For `lib::widget` in the example of the class, it writes:
        @code{.xml}
        <compound kind="class">
          <name>lib::widget</name>
          <filename>lib/widget.html</filename>
          <base>lib::base</base>
          <class kind="struct">lib::widget::nested</class>
          ... <member> elements, see writeMembers ...
        </compound>
        @endcode

        The record `lib::box` contributes a
        `<templarg>class T</templarg>` for its parameter, and the compound
        of a concept has only the name and the filename.

        @param I The record or concept.
        @param copyName When set, the compound is named this instead of
        `I`, so it is a copy of the compound of `I` under that name, which
        is how a using-declared class is written. A copy has no nested
        compounds; the ones of the copied class are written with that
        class.
    */
    template<class T>
    requires std::derived_from<T, Symbol>
    void
    writeScope(T const& I, std::string const* copyName = nullptr);

    /*  Visit the members of a scope and the members of its inline namespaces.

        # Example
        @code{.cpp}
        namespace lib {
        struct early {};
        inline namespace v3 { struct late {}; }
        }
        @endcode

        For `lib`, it visits `early`, `v3` and `late`, and
        `Corpus::visitMembers` visits only `early` and `v3`. With
        `inline-namespace-members: copy`, `late` is in the lists of both
        namespaces, and it is visited once.

        The members that a class inherits are not visited.
    */
    template<class T, class F>
    requires std::derived_from<T, Symbol> &&
        SymbolKindVisitor<F>
    void
    visitPotentiallyInlinedMembers(T const& I, F&& f) const;

    /*  Visit the members that are not in `seen`, and add each one to it.
    */
    template<class T, class F>
    requires std::derived_from<T, Symbol> &&
        SymbolKindVisitor<F>
    void
    visitPotentiallyInlinedMembers(
        T const& I, F&& f, std::unordered_set<SymbolID>& seen) const;

    /*  Write the members of a namespace or a record inside its compound.

        That is the `<namespace>` elements for its inline namespaces and for
        the namespaces such an inline namespace holds, the `<class>` elements
        of its records, and its `<member>` elements.

        # Example
        In the example of the class, the compound of `lib` has the inline
        namespace `v3`, and the class of `v3` as a member of `lib`:
        @code{.xml}
        <compound kind="namespace">
          <name>lib</name>
          <filename>lib.html</filename>
          <namespace>lib::v3</namespace>
          <class kind="struct">lib::base</class>
          ...
          <class kind="struct">lib::late</class>
        </compound>
        @endcode
        With a namespace `deep` in `v3`, the compound of `lib` has the element
        `<namespace>lib::deep</namespace>` too.

        This is the output with `inline-namespace-members` as `keep` or
        `copy`. With `move`, the corpus has no `v3`, so `lib` has the class and
        no `<namespace>` element.

        The members a record inherits are left out, as the compound of the
        base class describes them. Members for which no page is generated
        are left out too.

        @param I The namespace or record to write the members of.
    */
    template<class T>
    requires std::derived_from<T, Symbol>
    void
    writeMembers(T const& I);

    /*  Write the `<member kind="function">` of a function.

        `<type>` is the return type, which is empty for a constructor, a
        destructor and a conversion function. `<arglist>` is the text that
        `detail::functionParametersAsText` returns.
    */
    void
    writeFunctionMember(FunctionSymbol const& I);

    /*  Write the `<member kind="enumeration">` of an enumeration.

        Only a scoped enumeration gets `<enumvalue>` children. The enumerators
        of an unscoped one are members of the scope around it, which
        `writeUnscopedEnumerators` writes.
    */
    void
    writeEnumMember(EnumSymbol const& I);

    /*  Write one `<member kind="enumvalue">` for each enumerator of an unscoped enumeration.

        A tagfile reader looks such an enumerator up in the scope around the
        enumeration, so it is written there.
    */
    void
    writeUnscopedEnumerators(EnumSymbol const& I);

    /*  Write the `<member kind="typedef">` of a type alias.

        `<type>` holds the type it stands for, as the source wrote it, such as
        `int`.
    */
    void
    writeTypedefMember(TypedefSymbol const& I);

    /*  Write the `<member kind="variable">` of a variable.
    */
    void
    writeVariableMember(VariableSymbol const& I);

    /*  Write the `<member>` of each declaration a using-declaration
        introduces.

        The member is written in the compound of the scope that declares the
        using-declaration, with the page and anchor of the declaration the
        introduced name stands for.

        # Example
        @code{.cpp}
        struct Base { int size() const; };
        struct Mid : private Base { using Base::size; };
        @endcode
        The compound of `Mid` has the function, with the page of
        `Base::size`:
        @code{.xml}
        <member kind="function">
          <type>int</type>
          <name>size</name>
          <anchorfile>Base/size.html</anchorfile>
          <anchor/>
          <arglist>() const</arglist>
        </member>
        @endcode

        As in Doxygen, the names are members of the scope that declares the
        using-declaration, where a reader looks for them.

        Nothing is written for a declaration that is a record, which
        `writeUsedRecord` writes as a compound instead, for a constructor or a
        destructor of a base class, which the class keeps its own of, for a
        `using enum` declaration, and for a declaration the project does
        not generate. An overload set contributes one member per overload.

        @param I The using-declaration.
    */
    void
    writeUsedMembers(UsingSymbol const& I);

    /*  Write the compound of a class a using-declaration introduces, under the name of the using-declaration.

        This lets a lookup of `app::widget` find the members of `lib::widget`. The
        copy has no nested compounds, and nothing is written when `usedRecord`
        gives null.
    */
    void
    writeUsedRecord(UsingSymbol const& I);

    /*  Return the class a using-declaration introduces, or null.

        It is the first declaration that is a record `shouldGenerate`
        accepts. It is null for a `using enum`, whose names are enumerators,
        and for a using-declaration with no name of its own.
    */
    RecordSymbol const*
    usedRecord(UsingSymbol const& I) const;

    // ==================================================
    // URLs
    // ==================================================

    // The `<filename>` of a symbol: its page in this output, as
    // `lib/box.html`, or the default file with the anchor in a single page
    template<class T>
    requires std::derived_from<T, Symbol>
    std::string
    generateFilename(T const& I);

    // The `<anchorfile>` and `<anchor>` of a member, as a pair. In multipage
    // output the file is the page, as `lib/widget/data.html`, and the anchor is
    // what follows a `#` in its URL, often nothing. In a single page the file
    // is the default file and the anchor is the fragment of the symbol
    template<class T>
    requires std::derived_from<T, Symbol>
    std::pair<std::string, std::string>
    generateFileAndAnchor(T const& I);

    TagfileWriter(
        Corpus const& corpus,
        Config const& config,
        hbs::HandlebarsURLGenerator const& urlGenerator,
        llvm::raw_ostream& os,
        std::string_view defaultFilename) noexcept;
};

} // mrdocs


#endif // MRDOCS_LIB_GENERATORS_HBS_TAGFILEWRITER_HPP