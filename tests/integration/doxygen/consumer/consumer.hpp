//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_TEST_INTEGRATION_DOXYGEN_CONSUMER_CONSUMER_HPP
#define MRDOCS_TEST_INTEGRATION_DOXYGEN_CONSUMER_CONSUMER_HPP

// The consumer half of the tagfile round trip. Its comment refers to the
// library in library/lib.hpp, which neither tool reads here: it only reads the
// tagfile the other tool wrote for it. Both tools take the references as
// written, so the checks in CheckMrdocsToDoxygen.cmake and
// CheckDoxygenToMrdocs.cmake list the same names.

namespace app {

/** References to the library.

    A class, @ref lib::widget, and a nested class, @ref lib::widget::nested.
    Members, @ref lib::widget::h(int) and @ref lib::widget::value, and the
    constructor @ref lib::widget::widget(int).
    Overloads, @ref lib::f(int) and @ref lib::f(double).
    Specializations, @ref lib::box, @ref lib::box< int > and
    @ref lib::box< T * >. A member of a specialization,
    @ref lib::box< int >::get_int.
    Enumerations, @ref lib::widget::shade and @ref lib::widget::color, and the
    value @ref lib::widget::red.
    Aliases, @ref lib::widget_alias, @ref lib::handle, @ref lib::box_alias
    and @ref lib::widget::size_type.
    A variable, @ref lib::var.
    Names that using-declarations introduce, @ref lib::os, @ref lib::os::run
    and @ref lib::ofree(int).
    Names in an inline namespace, @ref lib::gadget and @ref lib::gadget::run.
*/
void
consume();

} // app

#endif // MRDOCS_TEST_INTEGRATION_DOXYGEN_CONSUMER_CONSUMER_HPP
