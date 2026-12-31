// A template passed as a template argument keeps the namespace it is written
// with, as the type `lib::other<int>` does. The two templates named `alloc` are
// not the same one.

namespace lib {
template<class T> struct alloc {};
template<class T> struct other {};
template<class T, template<class> class C> struct rebind {};
}

namespace app {
template<class T> struct alloc {};

void f(lib::rebind<lib::other<int>, lib::alloc>);
void f(lib::rebind<lib::other<int>, alloc>);
void f(lib::rebind<lib::other<int>, ::lib::other>);
}
