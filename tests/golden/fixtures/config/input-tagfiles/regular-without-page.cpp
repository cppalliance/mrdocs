namespace lib {
inline namespace v2 {
struct widget {};
}

/// The colors of a widget.
enum class color {
    /// The color of a warning.
    red
};
}

/// A namespace of the project.
namespace app {
/** Paint a widget.

    The namespace @ref lib has no page here, and the tagfile lists it.
    The inline namespace @ref lib::v2 has no page here, and the tagfile
    lists it.
    The enumerator @ref lib::color::red is on the page of its enum.
*/
void
paint();
}
