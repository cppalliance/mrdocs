//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

// The texts that a tagfile has for the objects of the corpus.

#ifndef MRDOCS_LIB_GENERATORS_HBS_DETAIL_TAGFILEWRITER_METADATAASTEXT_HPP
#define MRDOCS_LIB_GENERATORS_HBS_DETAIL_TAGFILEWRITER_METADATAASTEXT_HPP

#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <string>
#include <vector>

namespace mrdocs::detail {

/*  Return a template parameter as the `<templarg>` of a tagfile has it.

    # Example
    @code{.cpp}
    template<class T, class C = char, int V = 0, typename T::type W = 0>
    struct many {};
    @endcode

    The compound of `many` has one line per parameter:

    @code{.xml}
    <templarg>class T</templarg>
    <templarg>class C</templarg>
    <templarg>int V</templarg>
    <templarg>typename T::type W</templarg>
    @endcode

    # Differences from the source
    The text is the one that Doxygen writes:

    @li The default argument is not in it.
    @li A type-constraint takes the place of `class`. With a concept `always`,
    the pack `template<always... Ts>` gives `always... Ts`.
    @li `template<class> class X` gives `template<> class X`.

    @param param The parameter.
    @param allParams The parameters of the template. A constant parameter with
    a type such as `T::type` has a `typename` when `T` is one of them.
*/
std::string
templateParameterAsText(
    TParam const& param, std::vector<Polymorphic<TParam>> const& allParams);

/*  Return the parameters and the qualifiers of a function as an `<arglist>` has them.

    # Example
    @code{.cpp}
    struct widget
    {
        void resize(int width, int height) noexcept;
        int area(this widget const& self);
        void log(char const*, ...) const&;
    };
    @endcode

    The texts are `(int width, int height) noexcept`,
    `(this const widget& self)` and `(const char*, ...) const &`.

    @param function The function.
*/
std::string
functionParametersAsText(FunctionSymbol const& function);

/*  Return the name of a base class, qualified from the global namespace.

    # Example
    @code{.cpp}
    namespace lib {
    template <class T> struct box {};
    template <class T> using boxed = box<T>;
    struct derived : boxed<int> {};
    }
    @endcode

    The base of `derived` gives `lib::box<int>`. A reader of the tagfile looks
    for that class, and has no members for the alias `lib::boxed<int>`.

    # Classes that are not in the corpus
    With `using text = std::string` in `lib`, a base `text` gives `lib::text`
    when the corpus does not have `std::string`. A base `std::string` gives
    the text of the source.

    @param corpus The corpus with the class.
    @param base The base class.
*/
std::string
baseClassAsText(Corpus const& corpus, BaseInfo const& base);

/*  Return the qualified name of a member of a namespace or of its inline namespaces.

    # Example
    @code{.cpp}
    namespace lib {
    inline namespace v3 { struct late {}; }
    }
    @endcode

    With `lib` as the scope, `late` gives `lib::late`. With `v3` as the scope,
    it gives `lib::v3::late`.

    @param corpus The corpus with both symbols.
    @param member The member.
    @param scope The namespace or the class that `member` is a member of.
*/
std::string
nameAsPotentiallyInlinedMemberOf(
    Corpus const& corpus, Symbol const& member, Symbol const& scope);

} // mrdocs::detail

#endif // MRDOCS_LIB_GENERATORS_HBS_DETAIL_TAGFILEWRITER_METADATAASTEXT_HPP
