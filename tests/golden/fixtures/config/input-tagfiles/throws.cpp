namespace lib {
struct my_error {};
}

namespace lib {
/** Raise an error of the library.

    @throws my_error always, written from the scope of the function.
    @throws lib::my_error always, written in full.
    @throws std::out_of_range when the index is past the end.
    @throws wrapped<int> when a library call fails, with its template arguments.
    @throws wrapped<char> when another call fails, which names the template.
*/
void
raise(int index);
}

/** A function outside the library.

    @throws lib::my_error when it fails.
    @throws std::runtime_error when it cannot continue.
    @throws unknown_error when nothing documents the name.
*/
void
fail();
