namespace lib {
template<class T> struct box { void primary_only(); };
}
namespace app {
struct point {};
}
namespace lib {
template<> struct box<app::point> { void point_only(); };
template<> struct box<int> { void int_only(); };
template<> struct box<int*> { void pointer_only(); };
}

namespace fmtlike {
template<bool B, class T = void> struct enable_if {};
template<class T> struct enable_if<true, T> { using type = T; };
template<bool B, class T = void> using enable_if_t = typename enable_if<B, T>::type;
template<class T> struct is_integral { static constexpr bool value = false; };

/// The primary template.
template<class T, class Char = char, class Enable = void>
struct formatter
{
    void primary_only();
};

/// Selected by `enable_if`.
template<class T, class Char>
struct formatter<T, Char, enable_if_t<is_integral<T>::value>>
{
    void integral_only();
};
}

namespace app {

/** The arguments of a name are looked up from the scope the name is written in.

    @ref lib::box<point> is the specialization for `app::point`, with
    @ref lib::box<point>::point_only, and not the primary template. The
    signature links the same one. @ref ::app::point is a name from the global
    scope.

    @ref fmtlike::formatter<int> cannot tell whether the specialization that
    `enable_if` selects applies, so it names the primary template, in the
    reference and in the signature, and does not warn. A member of it is
    looked up in the primary template, as in
    @ref fmtlike::formatter<int>::primary_only and
    @ref fmtlike::formatter<double>::primary_only.
*/
void
use(lib::box<point> b, fmtlike::formatter<int> f);

/** The qualifiers of an argument are part of the type.

    A `volatile` or `const` pointer is not the type of the explicit
    specializations `lib::box<app::point>`, `lib::box<int>` and
    `lib::box<int*>`, so the signature links the primary template.
*/
void
qualified(
    lib::box<volatile point> v,
    lib::box<int* const> p,
    lib::box<volatile int> i,
    lib::box<int*> q);

}

namespace constrained {
template<class T> concept integral_like = __is_integral(T);
template<class T> struct k5 { void prim(); };
template<integral_like T> struct k5<T*> { void intptr(); };
template<class T> struct opt {};
template<class T> struct hasher { void prim(); };
template<integral_like T> struct hasher<opt<T>> { void intopt(); };
}

namespace app {

/** A type-constraint on a template parameter of a partial specialization may
    reject the arguments the pattern fits, so @ref constrained::k5<double*> and
    @ref constrained::hasher<constrained::opt<double>> name the primary
    template, in the reference and in the signature.
*/
void
constrained_use(
    constrained::k5<double*> a,
    constrained::hasher<constrained::opt<double>> b);

}
