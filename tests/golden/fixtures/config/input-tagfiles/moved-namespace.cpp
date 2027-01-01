namespace ext {
/// The first version.
inline namespace v1 {
/// A widget.
struct widget {};
}
}

namespace proj {
/// An inline namespace no tagfile lists.
inline namespace v2 {
/// A gadget.
struct gadget {};
}

/** Paint a widget.

    The tagfile lists @ref ext::v1 and @ref ext::v1::widget.
    The class @ref ext::widget has its own page here.
    No tagfile lists @ref proj::v2 or @ref proj::v2::gadget.
    The class @ref proj::gadget has its own page here.
*/
void
paint(ext::widget w, gadget g);
}
