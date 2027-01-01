#include "fake-std/std.hpp"

namespace app {

using str = std::string;
using sv = std::string_view;
using str2 = str;

} // app

/** Members through a user alias of a standard type link to the type.

    The alias, @ref app::str, is a symbol of the project and resolves to it.
    A member through it, @ref app::str::size, a member through an alias of
    that alias, @ref app::str2::size, and one through a view,
    @ref app::sv::data, link to the members of the standard type the alias
    stands for.
*/
void
f();
