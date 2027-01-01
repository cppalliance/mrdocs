namespace lib {
inline namespace v1 {
struct widget
{
    void run();
};

void f();
} // v1

void f();
} // lib

/** Use a library that a tagfile lists with its inline namespace.

    The tagfile lists @ref lib::v1::widget and its member
    @ref lib::v1::widget::run in the inline namespace, and two functions
    with one name, @ref lib::f and @ref lib::v1::f, each on its own page.
*/
lib::widget
make();
