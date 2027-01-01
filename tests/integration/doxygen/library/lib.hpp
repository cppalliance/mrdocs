//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

// The library half of the tagfile round trip. It holds one symbol of each form
// the references of consumer/consumer.hpp name.
#ifndef MRDOCS_TEST_INTEGRATION_DOXYGEN_LIBRARY_LIB_HPP
#define MRDOCS_TEST_INTEGRATION_DOXYGEN_LIBRARY_LIB_HPP

namespace other {

/** A class that a using-declaration brings into `lib`.
*/
struct os
{
    /** Runs.
    */
    void run();
};

/** A function that a using-declaration brings into `lib`.
*/
void ofree(int);

/** An overload of the function that a using-declaration brings into `lib`.
*/
void ofree(double);

} // other

namespace lib {

/** A widget.
*/
class widget
{
public:
    /** The default constructor.
    */
    widget();

    /** A constructor from a value.
    */
    explicit widget(int value);

    /** The destructor.
    */
    ~widget();

    /** A function.
    */
    void h() const;

    /** An overload of the function.
    */
    void h(int n);

    /** A nested class.
    */
    struct nested
    {
        /** A member of the nested class.
        */
        void deep();
    };

    /** A scoped enumeration.
    */
    enum class shade
    {
        /// The light shade
        light,
        /// The dark shade
        dark
    };

    /** An unscoped enumeration.
    */
    enum color
    {
        /// Red
        red,
        /// Green
        green
    };

    /** A member alias.
    */
    using size_type = unsigned;

    /** A data member.
    */
    int value;
};

/** A class template.
*/
template<class T>
struct box
{
    /** A member of the primary template.
    */
    T get();
};

/** An explicit specialization.
*/
template<>
struct box<int>
{
    /** A member of the explicit specialization.
    */
    int get_int();
};

/** A partial specialization.
*/
template<class T>
struct box<T*>
{
    /** A member of the partial specialization.
    */
    T* ptr();
};

/** An alias of a class.
*/
using widget_alias = widget;

/** A typedef.
*/
typedef int handle;

/** An alias template.
*/
template<class T>
using box_alias = box<T>;

/** A free function.
*/
void f(int);

/** An overload of the free function.
*/
void f(double);

/** A free variable.
*/
extern int var;

using other::os;
using other::ofree;

inline namespace v2 {

/** A class in an inline namespace.
*/
struct gadget
{
    /** A member of the class in an inline namespace.
    */
    void run();
};

} // v2

} // lib

#endif // MRDOCS_TEST_INTEGRATION_DOXYGEN_LIBRARY_LIB_HPP
