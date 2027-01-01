namespace lib {
inline namespace v2 {

/** A widget
*/
struct widget {};

/** Make a widget
*/
widget make_widget();

} // v2

/** Inside lib

    See @ref v2::widget and @ref v2::make_widget
*/
void inside();

} // lib

namespace a {
inline namespace b {
inline namespace c {

/** The nested one
*/
struct x {};

} // c
} // b
} // a

inline namespace v1 {

/** In a global inline namespace
*/
struct g {};

} // v1

namespace a {
inline namespace v1 {
namespace n {
inline namespace v1 {

/** The same name in two contexts
*/
struct y {};

} // v1
} // n
} // v1
} // a

/** A type that is its own member typedef
*/
struct S
{
    using type = S;
    int x;
};

namespace other {

/** A real namespace named like the inline one in lib
*/
namespace v2 {
struct gadget {};
} // v2

} // other

/** References with and without the inline namespaces

    See @ref lib::widget, @ref lib::v2::widget and @ref ::lib::v2::widget

    See @ref lib::v2::make_widget and @ref lib::v2::make_widget()

    See @ref a::x, @ref a::b::x, @ref a::b::c::x and @ref a::c::x

    See @ref other::v2::gadget

    See @ref v1::g, @ref ::v1::g and @ref g

    See @ref S::type::type::type::x

    See @ref a::v1::n::v1::y and @ref a::n::y
*/
void refs();
