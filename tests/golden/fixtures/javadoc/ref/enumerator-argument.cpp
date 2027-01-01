namespace lib {
enum align { left, right };
enum class color { red, green };

/// Primary pad
template<int W, int N> struct pad {
    /// Primary pad f
    void f();
};
/// Partial pad, whose parameter has the name of an enumerator
template<int left> struct pad<left, 0> {
    /// Partial pad f
    void f();
};

/// Primary q
template<align A, class T> struct q {
    /// Primary q f
    void f();
};
/// Partial q, whose parameter has the name of an enumerator
template<align right> struct q<right, int> {
    /// Partial q f
    void f();
};

/// Primary value trait
template<color C> struct vtrait {
    /// Primary v
    void f();
};
/// Red value trait
template<> struct vtrait<color::red> {
    /// Red v
    void f();
};

enum side { L, R };
template<side S> struct tag {};
/// An alias whose type names the enumerator `R`
template<int N> using with_r = tag<R>;
/// Primary sel
template<class T, int N> struct sel {
    /// Primary sel f
    void f();
};
/// Partial sel, whose parameter has the name of an enumerator its alias uses
template<int R> struct sel<with_r<0>, R> {
    /// Partial sel f
    void f();
};

/// Outer, whose parameter has the name of an enumerator
template<int left> struct outer {
    /// Primary p
    template<int A, int B> struct p {
        /// Primary p f
        void f();
    };
    /// Partial p, which names the parameter of outer
    template<int A> struct p<A, left> {
        /// Partial p f
        void f();
    };
};

constexpr int b = 7;
/// Primary vb
template<int N> struct vb {
    /// Primary vb f
    void f();
};
/// vb of the variable b
template<> struct vb<b> {
    /// Variable vb f
    void f();
};

template<align A> struct tg {};
template<int X, align A> struct tg3 {};
/// Outer2, whose parameter has the name of an enumerator its aliases use
template<align left> struct outer2 {
    using L = tg<left>;
    template<int X> using M = tg3<X, left>;
    /// Primary pL
    template<class T, class U> struct p {
        /// Primary pL f
        void f();
    };
    /// Partial pL
    template<class T> struct p<T, L> {
        /// Partial pL f
        void f();
    };
    /// Primary qM
    template<class T, class U> struct q {
        /// Primary qM f
        void f();
    };
    /// Partial qM
    template<class T> struct q<T, M<1>> {
        /// Partial qM f
        void f();
    };
};
}

namespace app {
/// See @ref lib::pad<3, 0>::f
void ref_pad();
/// @copydoc lib::pad<3, 0>::f
void copy_pad();
/// See @ref lib::q<lib::left, int>::f
void ref_q();
/// @copydoc lib::q<lib::left, int>::f
void copy_q();
/// See @ref lib::vtrait<lib::color::red>::f
void ref_red();
/// See @ref lib::vtrait<lib::color::green>::f
void ref_green();
/// The alias type names the enumerator: @ref lib::sel<lib::tag<lib::R>, 5>::f
void ref_alias_body();
/// The parameter of outer is 5, not the enumerator: @ref lib::outer<5>::p<1, lib::left>::f
void ref_enclosing_parameter();
/// A variable argument: @ref lib::vb<lib::b>::f
void ref_variable();
/// Another value: @ref lib::vb<3>::f
void ref_other_variable_value();
/// Too few arguments: @ref lib::pad<>::f
void ref_too_few();
/// L is tg<right> here: @ref lib::outer2<lib::right>::p<int, lib::tg<lib::left>>::f
void ref_member_alias();
/// M<1> is tg3<1, right> here: @ref lib::outer2<lib::right>::q<int, lib::tg3<1, lib::left>>::f
void ref_member_alias_template();
}
