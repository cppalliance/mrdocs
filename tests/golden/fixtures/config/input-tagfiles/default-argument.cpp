namespace app {
/// A function of the library.
void
f(int a = 0);
}

/** A function that names the others.

    @see @ref app::f(int a = 0)
    @see @ref app::f(int b = 1, char c = ',')
    @see @ref app::f(int)
    @see @ref lib::g(int a = 0)
    @see @ref lib::g(int)
*/
void
caller();

namespace app {
/// An overload of the function.
void
f(int b = 1, char c = ',');
}
