namespace lib {
/** A class with a see-below function. */
struct s {
    /** A see-below function. @seebelow */
    void f(int);
};
}

/** A see-below class. @seebelow */
struct widget {};

/** See-below symbols compared with the entries of a tagfile.

    The function of the project goes before the overload of the tagfile that
    has the qualifiers written: @ref lib::s::f(int) const.

    The `widget` of the specialization the tagfile lists is not the see-below
    class of the project, so the reference links to the template:
    @ref ext::tr<widget>.
*/
void
refs();
