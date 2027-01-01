/** A page at the top of the output.

    It refers to @ref other::socket, @ref geom::circle and
    @ref ns::response_factory.

    It also refers to @ref named::widget, with a location that is not a URL,
    and to @ref ext::thing, whose location has no leading dot.
    The location of @ref cdn::widget is a URL without a scheme.
*/
struct top
{
};

namespace outer {
namespace inner {

/** A page two directories down.

    It refers to @ref other::socket, @ref geom::circle and
    @ref ns::response_factory.

    It also uses @ref odd::thing::get and @ref odd::thing::quote, whose
    locations need escaping, and @ref named::widget. Its @ref ext::thing
    has a location with no leading dot, and the one of @ref cdn::widget
    is a URL without a scheme.
*/
struct nested
{
};

} // namespace inner
} // namespace outer
