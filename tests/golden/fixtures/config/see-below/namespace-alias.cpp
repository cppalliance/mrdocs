namespace lib {
/** The function of the outer namespace. */
void g();
}

namespace outer {
namespace lib {
/** The function of the inner namespace. */
void g();
}

/** An alias of the outer `lib`. */
namespace A = ::lib;
}

/** A name through an alias of a see-below namespace.

    The alias names the outer namespace, whatever its written name finds from
    `outer`: @ref outer::A::g.
*/
void
refs();
