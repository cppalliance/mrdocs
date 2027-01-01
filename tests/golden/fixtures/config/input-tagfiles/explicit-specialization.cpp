namespace lib {
struct base {};
template<class T, class U = int>
struct box
{
    void primary_only();
};
template<>
struct box<char, int>
{
    void spec_only();
    struct declared {};
};
}

/** A parameter that is an explicit specialization of a library template.

    The tagfile lists the primary template and the specialization
    `lib::box<char, int>`, and `lib::box<char>` links to the page of the
    specialization. `lib::box<double>` is an implicit instantiation and links
    to the page of the primary template.
*/
void
sig(lib::box<char> b, lib::box<double> d);

/** A class that derives from a library class and from one of its explicit specializations.

    `mine` inherits the members of the specialization, such as `spec_only`.
    It does not inherit `primary_only`.
*/
struct mine
    : lib::base
    , lib::box<char>
{
};

/** References to the specialization and to its member.

    A reference names the specialization when it writes every argument, as
    in `lib::box<char, int>`: @ref lib::box<char, int> and
    @ref lib::box<char, int>::spec_only. The tagfile lists no default for
    `U`, so `lib::box<char>` is matched on the argument it has, and the
    specialization is the only one that starts with `char`:
    @ref lib::box<char>.
*/
void
refs();

/** A member type of the specialization in a signature.

    The headers declare `lib::box<char, int>::declared` and the project does
    not extract it. The tagfile lists it, and both the signature and the
    reference @ref lib::box<char, int>::declared link to its page.
*/
void
declared(lib::box<char, int>::declared d);
