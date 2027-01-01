namespace lib {
/** A container. */
template<class T>
struct box
{
    /** A position. */
    struct iterator {};
};

/** Take a number. */
void f(int);

/** Take a position in a box of numbers. */
void f(box<int>::iterator);

/** Take a position in a box of characters. */
void f(box<char>::iterator);
}

/** References to overloads that take a name after template arguments.

    The project declares three overloads of `lib::f`:
    @ref lib::f(int),
    @ref lib::f(lib::box<int>::iterator), and
    @ref lib::f(typename lib::box<char>::iterator).

    The tagfile lists three overloads of `ext::h`:
    @ref ext::h(int),
    @ref ext::h(ext::vec<int>::iterator), and
    @ref ext::h(ext::vec<char>::iterator).
*/
void
refs();
