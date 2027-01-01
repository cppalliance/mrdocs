// The names around an inline namespace, in the three settings of
// inline-namespace-members, one per fixture. With `move`, the references that
// write `v3`, `nested` or `a::b` find nothing. The others resolve in all three.

namespace lib {

/// A namespace that is not inline.
namespace v1 {

/** A type of the namespace that is not inline.
*/
struct widget
{
};

} // namespace v1

/// A namespace that is not inline.
namespace v2 {

/** A type of the namespace that is not inline.
*/
struct widget
{
};

} // namespace v2

/// The inline namespace: its members are members of `lib` too.
inline namespace v3 {

/** A type of the inline namespace.

    Named with the inline namespace, @ref v3::widget, and without it,
    @ref widget, which is the same type.
*/
struct widget
{
};

/// An inline namespace inside the inline namespace.
inline namespace nested {

/** A type of the nested inline namespace.

    Named with the inline namespace around it, @ref nested::x, and without
    it, @ref x, which is the same type.
*/
struct x
{
};

} // namespace nested

} // namespace v3

/** A function of the namespace.

    The namespaces, @ref v1, @ref v2 and @ref v3. The type of the inline
    namespace, named with it, @ref v3::widget, and without it, @ref widget.
    The types of the namespaces that are not inline, which keep the name of
    the namespace: @ref v1::widget and @ref v2::widget. The nested inline
    namespace, @ref nested, and its type, @ref nested::x.
*/
void
inside();

} // namespace lib

/** A function of the global namespace.

    The type of the inline namespace, named with it, @ref lib::v3::widget,
    and without it, @ref lib::widget. The types of the namespaces that are
    not inline, @ref lib::v1::widget and @ref lib::v2::widget. The nested
    inline namespace, named with the inline namespace around it,
    @ref lib::v3::nested, and without it, @ref lib::nested. The namespaces
    themselves, @ref lib::v1, @ref lib::v2 and @ref lib::v3.
*/
void
outside();

namespace a {

/// An inline namespace inside a namespace that is not inline.
inline namespace b {

/// A namespace inside the inline namespace.
namespace c {

/** A type of a namespace that an inline namespace holds.
*/
struct x
{
};

} // namespace c

} // namespace b

} // namespace a

/** A function of the global namespace.

    A type of a namespace that an inline namespace holds, named with the
    inline namespace, @ref a::b::c::x, and without it, @ref a::c::x. The
    namespaces themselves, @ref a::b and @ref a::c.
*/
void
nested();
