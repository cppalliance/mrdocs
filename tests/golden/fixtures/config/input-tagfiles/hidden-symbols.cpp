namespace ext {
/// A widget.
struct widget {};

/// The colors of a widget.
enum class color {
    /// The color of a warning.
    red
};
}

/// A namespace no tagfile lists.
namespace proj {
/** Paint a widget.

    The namespace @ref ext has no page here, and the tagfile documents it.
    The enumerator @ref ext::color::red is on the page of its enum.
    The class @ref ext::widget has its own page.
    The namespace @ref proj has no page here, and no tagfile lists it.
*/
void
paint(ext::widget w, ext::color c = ext::color::red);
}
