namespace ext {
template<class T> struct ptr {};
}

namespace lib {
/** A box. */
template<class T>
struct box {};

/** A box of characters. */
template<>
struct box<char> {};

/** An outer template. */
template<class T>
struct a {
    /** A member of it. */
    struct b {};
};

/** A list. */
template<class... Ts>
struct tl {};

/** A box with a default argument. */
template<class T = void>
struct df {};

namespace na {
/** A box of the first namespace. */
template<class T>
struct box {
    /** Its node. */
    struct node {};
};
}

namespace nb {
/** A box that derives from the other one with another argument. */
template<class T>
struct box : na::box<T*> {};
}

/** A list of anything. */
template<class T>
struct tr {};
}

/** A list with no argument.

    The reference @ref lib::tl<> links to the page of the tagfile.
*/
void
empty_list();

/** A default argument left out.

    The reference @ref lib::df<> and @ref lib::df<void> link to the page of
    the tagfile.
*/
void
defaulted();

/** A member inherited from a specialization with another argument.

    The signature links to the primary template of the project.
*/
void
inherited_node(lib::tr<lib::nb::box<int>::node>);

/** A specialization that only the tagfile documents.

    The reference @ref lib::box<ext::ptr<int>> links to the page of the
    tagfile. No header declares the specialization, so the signature links to
    the primary template of the project.
*/
lib::box<ext::ptr<int>>
of_pointer();

/** A specialization that the project documents as well.

    The signature and the reference @ref lib::box<char> link to the page of
    the project.
*/
lib::box<char>
of_char();

/** A specialization that nothing documents.

    The signature and the reference @ref lib::box<int> link to the primary
    template of the project.
*/
lib::box<int>
of_int();

/** A specialization whose entry has no page.

    The signature and the reference @ref lib::box<long> link to the primary
    template of the project.
*/
lib::box<long>
of_long();

/** A specialization of a member of a specialization.

    The reference @ref lib::box<lib::a<int>::b> links to the page of the
    tagfile. No header declares the specialization, so the signature links to
    the primary template of the project.
*/
lib::box<lib::a<int>::b>
of_member();

/** A function of a specialization that only the tagfile documents.

    @relates lib::box<ext::ptr<int>>
*/
void
poke();
