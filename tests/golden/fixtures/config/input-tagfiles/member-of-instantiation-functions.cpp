namespace lib {
template<class T>
struct tbox
{
    void put(int);
    int get(int);
    int get(double);
    bool operator==(tbox const&) const;
    struct nest
    {
        void f(int);
    };
};

template<class T>
struct mb
{
    template<class U> void mf(U);
    void g(int);
};
template<class T>
struct mb<T*>
{
    template<class U> void mf(U);
    void g(int);
};
template<>
struct mb<char>
{
    void mf(int);
    void g(int);
};
}

/** A signature that names function members of an instantiation.

    The tagfile lists the class template `lib::tbox` with overloaded
    functions, an operator and a nested class. A function of an
    instantiation links to the overload its parameters select, so
    `lib::tbox<long>::get(double)` links to the `double` overload.
*/
struct user
{
    friend void lib::tbox<long>::put(int);
    friend int lib::tbox<long>::get(double);
    friend bool lib::tbox<long>::operator==(lib::tbox<long> const&) const;
    friend void lib::tbox<long>::nest::f(int);
};

/** References to a member function template of an instantiation.

    The tagfile lists `mf` as a member template of the primary and of the
    partial specialization, and as a plain member of the explicit
    specialization `lib::mb<char>`. The class the arguments pick decides, so
    @ref lib::mb<long>::mf<int> and @ref lib::mb<long>::mf<int>(int) link
    the member of the primary, and @ref lib::mb<int*>::mf<int> links the
    member of the partial specialization.
*/
void
refs();
