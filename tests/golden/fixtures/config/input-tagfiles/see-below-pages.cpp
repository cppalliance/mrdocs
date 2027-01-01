namespace sb {
/** A color. */
enum color {
    /** Red. @seebelow */
    red
};

/** A class. @seebelow */
struct thing {};
}

/** See-below symbols that a tagfile lists as well.

    A reference to a see-below symbol links to the project. The class has a
    page of its own, @ref sb::thing. The enumerator has none, so it is shown
    on the page of its enum: @ref sb::color::red.
*/
void
refs();
