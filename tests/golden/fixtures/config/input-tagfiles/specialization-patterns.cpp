namespace lib {

template<class T> struct box { struct inner { int a; }; void prim(); };
template<class T> struct box<T*> { struct inner { int b; }; void ptr(); };
template<> struct box<long> { struct inner { int c; }; };

template<class T, unsigned long N> struct arr { void prim(); };
template<class T, unsigned long N> struct arr<T*, N> { void ptr(); };

template<class T> struct tsize { void prim(); };
template<class T, unsigned long N> struct tsize<arr<T, N>> { void ofarr(); };

template<class T> struct tt { void prim(); };
template<template<class> class TT, class T> struct tt<TT<T>> { void tmpl(); };
template<class T> struct alloc {};

template<unsigned long N> struct bits {};
template<class T> struct hsh { void prim(); };
template<unsigned long N> struct hsh<bits<N>> { void ofbits(); };

enum class order { big, little };
template<class T, order O> struct buf { void prim(); };
template<order O> struct buf<int, O> { void intbuf(); };

struct hasty { using type = int; };
template<class T, int V> struct ty { void prim(); };
template<class T, typename T::type V> struct ty<T*, V> { void ptr(); };

template<class T, template<class> class C> struct is_spec { void prim(); };
template<template<class> class C, class T> struct is_spec<C<T>, C> { void yes(); };
template<class T> struct other {};

template<int A, int B> struct same { void prim(); };
template<int N> struct same<N, N> { void equal(); };

template<class T, class U> struct pr { void prim(); };
template<template<class> class TT, class T> struct pr<TT<T>, TT<T>> { void both(); };

} // namespace lib

/** Names of the partial specializations, and the member type of one. */
void
sig(
    lib::box<int*>::inner a,
    lib::box<int>::inner b,
    lib::box<long>::inner c,
    lib::arr<int*, 3> d,
    lib::tsize<lib::arr<int, 3>> e,
    lib::tt<lib::alloc<int>> f,
    lib::buf<int, lib::order::big> g,
    lib::ty<lib::hasty*, 1> h,
    lib::hsh<lib::bits<8>> i,
    lib::box<int*> j,
    lib::is_spec<lib::alloc<int>, lib::alloc> k,
    lib::arr<int, 3> l,
    lib::tsize<int> m,
    lib::tt<int> n,
    lib::same<3, 4> o,
    lib::same<3, 3> p,
    lib::pr<lib::alloc<int>, lib::other<int>> q,
    lib::pr<lib::alloc<int>, lib::alloc<int>> r,
    lib::is_spec<lib::alloc<int>, lib::other> t);

/** The members of the same partial specializations:
    @ref lib::arr<int*, 3>::ptr, @ref lib::tsize<lib::arr<int, 3>>::ofarr,
    @ref lib::tt<lib::alloc<int>>::tmpl, @ref lib::buf<int, lib::order::big>::intbuf
    @ref lib::ty<lib::hasty*, 1>::ptr and @ref lib::hsh<lib::bits<8>>::ofbits.

    The members of a name with a member written in a signature:
    @ref lib::box<int*>, @ref lib::box<int*>::inner,
    @ref lib::box<int*>::ptr and @ref lib::box<int>::prim.

    A template template parameter written bare in a pattern:
    @ref lib::is_spec<lib::alloc<int>, lib::alloc>::yes.

    Arguments that do not match keep the primary template:
    @ref lib::arr<int, 3>::prim, @ref lib::tsize<int>::prim,
    @ref lib::tt<int>::prim, @ref lib::same<3, 4>::prim,
    @ref lib::pr<lib::alloc<int>, lib::other<int>>::prim and
    @ref lib::is_spec<lib::alloc<int>, lib::other>::prim.

    Arguments that match a pattern with a repeated parameter:
    @ref lib::same<3, 3>::equal and
    @ref lib::pr<lib::alloc<int>, lib::alloc<int>>::both.
*/
void
refs();

namespace app {

template<class T> struct mine {};
template<class T> struct alloc {};

/** Template template arguments in a signature link the primary template,
    which is right whichever template the bare name stands for. */
void
g1(lib::is_spec<mine<int>, mine> a,
   lib::is_spec<app::mine<int>, app::mine> b,
   lib::is_spec<lib::alloc<int>, alloc> c,
   lib::is_spec<alloc<int>, alloc> d);

/** A reference picks the specialization from its scope:
    @ref lib::is_spec<mine<int>, mine>::yes.
*/
void
g2();

} // namespace app
