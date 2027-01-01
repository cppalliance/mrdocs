#include "derived.hpp"

/** References through derived.hpp into lib.hpp, which are documented by two
    tagfiles.

    A member of a nested class of the base of the base, @ref lib2::derived::Geometry::width,
    a member of the second base of that class, @ref lib2::derived::depth, a
    member of the base of its base, @ref lib2::derived::connect, an inherited
    member, @ref lib2::derived::show, and a member of the derived class,
    @ref lib2::derived::own. An alias template of derived.hpp that names a
    class template of lib.hpp, @ref lib2::tbox::wprim.
*/
void
chain();
