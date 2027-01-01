//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_GENERATORS_HBS_HANDLEBARSURLGENERATOR_HPP
#define MRDOCS_LIB_GENERATORS_HBS_HANDLEBARSURLGENERATOR_HPP

#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <mrdocs/Platform.hpp>
#include <string>
#include <string_view>

namespace mrdocs::hbs {

/** Generates the URLs of the pages that a Handlebars generator writes.

    With `multipage`, the class `lib::box` has the URL "/lib/box.html", and
    "#lib-box" in a single page.
*/
class HandlebarsURLGenerator final
{
    // The corpus with the symbols that the pages document
    Corpus const& corpus_;

    // The options that decide which symbols have a page, such as
    // `show-enum-constants`, and the form of a URL, such as `multipage`
    Config const& config_;

    // The extension of the pages, such as "html"
    std::string fileExtension_;

public:
    /** Constructor.

        @param corpus The corpus, which must outlive the object.
        @param config The configuration, which must outlive the object.
        @param fileExtension The extension of the pages, such as "html".
    */
    HandlebarsURLGenerator(
        Corpus const& corpus,
        Config const& config,
        std::string_view fileExtension)
        : corpus_(corpus)
        , config_(config)
        , fileExtension_(fileExtension)
    {
    }

    /** Get the URL a link to a symbol goes to, or nothing if there is no page.

        Here `lib` is the project, and `geom` is a library with a tagfile for
        the pages at "https://geom.example". The result is the first of these
        pages that exists:

        1. The page of the symbol. The class `lib::box` gives "/lib/box.html".
        2. The page of the primary template. The instantiation `lib::box<int>`
           gives "/lib/box.html".
        3. The page of the same member in the template. The class
           `lib::box<int>::inner` gives "/lib/box/inner.html".
        4. The page of the enum around an enumerator. With
           `show-enum-constants: false`, the enumerator `lib::color::red`
           gives "/lib/color.html".
        5. The page in a tagfile. The class `geom::point` gives
           "https://geom.example/point.html".
        6. The page in a tagfile of the primary template. When the tagfile
           lists `geom::list` and not `geom::list<T*>`, the partial
           specialization `geom::list<T*>` gives
           "https://geom.example/list.html".
        7. The page in a tagfile of the class or enum around the symbol. When
           the tagfile lists `geom::shape` and not `geom::shape::iterator`,
           `geom::shape::iterator` gives "https://geom.example/shape.html".

        A symbol that is implementation-defined, such as `lib::box::impl`, has
        no URL, even when a tagfile lists it: the project hides it.
    */
    Optional<std::string>
    getURL(Symbol const& I) const;

    /** Get the page URL for a name written in a scope.

        The name is looked up as a reference would be, so
        `geom::degenerate_polygon`, listed only by a tagfile, links to the page
        of the tagfile. Template arguments are kept.

        @param reference The written name.
        @param scope The symbol the name is written in.
        @return The page URL, or nothing when the name has no page.
    */
    Optional<std::string>
    getReferenceURL(
        std::string_view reference,
        SymbolID const& scope = SymbolID::global) const;

    /** Get the qualified anchor for a symbol, joined with `delim`.

        It joins the @ref Symbol::Anchor of each parent: '/' for multipage paths
        and '-' for fragments and heading ids, which must be unique on a page.

        @param I The symbol whose qualified anchor to build.
        @param delim The separator joining ancestor anchors.
        @return The qualified anchor for `I`.
    */
    std::string
    getQualifiedAnchor(Symbol const& I, char delim) const;

private:
    /*  Return the page of this output that a link to a symbol goes to, or nothing.

        It is one of the first four pages that `getURL` lists. A class that
        only a tagfile documents, such as `geom::point`, gives nothing.
    */
    Optional<std::string>
    getGeneratedPageURL(Symbol const& I) const;

    /*  Return the page a resolved name links to, or nothing.

        1. The page of the symbol, when this output has one. The name
           `lib::box` gives "/lib/box.html".
        2. The page of the tagfile that lists the name. The name `geom::point`
           gives "https://geom.example/point.html". The page of a
           specialization that only a tagfile lists, such as `lib::box<char>`,
           goes before the page of `lib::box`.
        3. The page that `getURL` gives the symbol.
    */
    Optional<std::string>
    getResolvedURL(Corpus::Resolved const& resolved) const;

    /** Get the canonical page URL for a symbol, assuming it is generated.

        @param I The symbol whose canonical URL to build.
        @return The canonical page URL for `I`.
    */
    std::string
    getCanonicalURL(Symbol const& I) const;
};

} // mrdocs::hbs

#endif // MRDOCS_LIB_GENERATORS_HBS_HANDLEBARSURLGENERATOR_HPP
