//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEPARSER_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEPARSER_HPP

// What a tagfile says, as the records it is made of: no keys, no URLs and no
// symbols, which the readers of these records build.

#include <mrdocs/Support/Error/Expected.hpp>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs::detail::tagfile {

/*  An enumerator, which Doxygen lists inside its enumeration's `<member>`.

    For `<enumvalue file="ns/derived.html" anchor="v1">red</enumvalue>`,
    `name` is "red", `file` "ns/derived.html" and `anchor` "v1".
*/
struct TagfileEnumerator
{
    // The text of `<enumvalue>`: the name of the enumerator, as in `red`
    std::string name;

    // The `file` attribute: the page the enumerator is documented on,
    // as in `ns/derived.html`. Empty when the tagfile gives none, and
    // the file of the enumeration is used then.
    std::string file;

    // The `anchor` attribute: the place on that page, as in `v1`
    std::string anchor;
};

/*  A `<member>`: a symbol a compound holds.

    cppreference writes `std::abs` with the `name` "abs(int)" and the
    `arglist` "(T... args)".
*/
struct TagfileMember
{
    // The `kind` attribute: `function`, `variable`, `typedef`,
    // `enumeration`, `enumvalue`, ...
    std::string kind;

    // The text of `<name>`, which may carry the parameters: `abs(int)`
    // above, or `push_back` in the cppreference tagfile
    std::string name;

    // The text of `<anchorfile>`: the page the member is documented on,
    // as in `cpp/numeric/math/abs` above
    std::string anchorFile;

    // The text of `<anchor>`: the place on that page, as in `e1` in
    // `<anchor>e1</anchor>`. Often empty.
    std::string anchor;

    // The text of `<type>`: the return type of a function, the type of a
    // variable, or the type a typedef stands for, as in `T` for
    // `abs(int)` above.
    std::string type;

    // The text of `<arglist>`: the parameter list of a function and the
    // qualifiers after it, as in `(T... args)` above or `(int x) const`
    // in a tagfile written by MrDocs. Empty for anything but a function.
    std::string arglist;

    // The `<enumvalue>` elements inside an enumeration, as in the `red`
    // of `<enumvalue file="ns/derived.html" anchor="v1">red</enumvalue>`,
    // with the name as its text
    std::vector<TagfileEnumerator> enumerators;
};

/*  A `<compound>`: a scope a reference can name.

    This element of the cppreference tagfile:

        <compound kind="namespace">
          <name>std</name>
          <filename></filename>
          <class kind="class">std::FILE</class>
          <member kind="function"> ... </member>
        </compound>

    reads as `kind` "namespace", `name` "std", an empty `fileName`,
    `classes` {"std::FILE"}, one entry in `members`, and `isNamespace`
    true. `forEachCompound` hands one of these to its callback for every
    compound it reads, and `TagfileIndex::insert` turns it into the entry
    of the scope and of what it holds. Without it a tagfile would give no
    scope and no page for a reference to link to.
*/
struct TagfileCompound
{
    // The `kind` attribute: `namespace`, `class`, `struct`, `union`,
    // `concept` or `file`.
    std::string kind;

    // The text of `<name>`: the qualified name, as `std::chrono`
    std::string name;

    // The text of `<filename>`: the page the compound is documented on,
    // as `cpp/io/c/FILE`. Empty when the tagfile gives the compound no
    // page, as the cppreference tagfile does for its namespaces.
    std::string fileName;

    // The `<member>` elements, as in the `abs(int)` member of `std`
    // above. Left empty at `TagfileCompoundDetail::Names`
    std::vector<TagfileMember> members;

    // The names of the namespaces a compound lists, from its
    // `<namespace>` elements: `std::chrono` for `std`, and `ns` for a
    // file compound that writes `<namespace>ns</namespace>`
    std::vector<std::string> namespaces;

    // The names of the classes a compound lists, from its `<class>`
    // elements: `std::FILE` for the `std` compound above, and
    // `lib::v2::widget::part` for the `<class>` element that names it
    std::vector<std::string> classes;

    // The base classes of a class, as written in its `<base>` elements,
    // as in `<base>lib::middle</base>` for the class `lib::derived`
    std::vector<std::string> bases;

    // The template parameters of a class template or a concept, as
    // written in its `<templarg>` elements, such as `class T` for
    // `<templarg>class T</templarg>`
    std::vector<std::string> templateParameters;

    // Whether this documents a namespace, true for the `std` compound
    // above
    bool isNamespace = false;
};

/** How much of each compound is kept.

    With `Names` the `<member>`, `<base>` and `<templarg>` elements are read
    and checked but not kept, so both readings reject the same tagfiles.
    `TagfileIndex::insert` reads with `Names` first, to find any error
    before it adds an entry.
*/
enum class TagfileCompoundDetail
{
    // The kind, the name, the file name and the lists of namespaces and
    // classes a compound names, which is what telling the inline
    // namespaces of a tagfile needs: reading the `std` compound above
    // with it leaves `members` empty
    Names,

    // Everything a compound says, members included: reading the `std`
    // compound above with it gives one entry in `members`
    Full
};

/** Read the compounds of a tagfile, one at a time.

    Compounds of a kind no reference can name, such as pages, are left out.
    A `file` compound gives its global members under an empty name. Only
    one compound is held in memory at a time.

    @param contents The whole content of the tagfile.
    @param detail How much of each compound to read.
    @param visit Called with each compound, in the order they are written.
    @return Nothing, or an error naming the line that stopped the reading.
*/
Expected<void>
forEachCompound(
    std::string_view contents,
    TagfileCompoundDetail detail,
    std::function<void(TagfileCompound&&)> const& visit);

} // mrdocs::detail::tagfile

#endif // MRDOCS_LIB_DETAIL_CORPUS_TAGFILEINDEX_TAGFILEPARSER_HPP
