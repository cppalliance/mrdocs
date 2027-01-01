namespace lib {
/// A class
struct s {};
/// A wrapper
template<class T> struct X {};

void f(int);
void f(X<int*>);
void f(X<int* const>);
void m(void (s::*)(int));
void m(void (s::*)(int) const);
void n(void (s::*)(int) &);
void n(void (s::*)(int) &&);
void p(void (*)(int));
void p(void (*)(long) noexcept);

/// @ref f(X<int* __restrict>)
void gnu_restrict();
/// @ref f(X<int* __restrict__ const>)
void gnu_restrict_const();
/// @ref f(X<int* restrict>)
void c_restrict();
/// @ref f(X<int* _Nonnull>)
void nonnull();
/// @ref f(X<int* _Nullable>)
void nullable();
/// @ref f(X<int* _Null_unspecified>)
void unspecified();
/// @ref m(void (s::*)(int) const)
void const_member();
/// @ref n(void (s::*)(int) &&)
void rvalue_member();
/// @ref p(void (*)(long) noexcept)
void noexcept_function();
}
