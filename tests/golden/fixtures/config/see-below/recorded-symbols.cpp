namespace lib {
/** A base. */
struct base {
    /** A member. */
    void m();
};

/** A template. @seebelow */
template<class T>
struct box : base {};

/** A partial specialization. */
template<class T>
struct box<T*> {};

/** A class with a base that records the see-below template. */
struct derived : box<int*> {};

/** A template with a member template. */
template<class T>
struct outer {
    /** A member template. @seebelow */
    template<class U>
    struct box : base {};
};

/** A template with an alias that records no symbol. */
template<class T>
struct user {
    /** A specialization of a dependent member template. */
    using inner = typename outer<T>::template box<int>;
};
}

/** Names that go through see-below templates.

    The base of `derived` is the symbol it records, so it has the member of
    that base: @ref lib::derived::m.

    The alias `inner` records no symbol, and the primary template that a
    lookup of its name finds is not the specialization it names, so
    @ref lib::user::inner::m names nothing.
*/
void
refs();
