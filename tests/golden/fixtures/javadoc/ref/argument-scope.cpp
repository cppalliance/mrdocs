namespace lib {
template<class T> struct alloc {};
/// Primary
template<class T, template<class> class U> struct is_spec {
    /// Primary yes
    struct yes {};
};
/// Partial
template<template<class> class U, class A>
struct is_spec<U<A>, U> {
    /// Partial yes
    struct yes {};
};
namespace app {
/// Library app widget
struct widget {};
}
/// Primary traits
template<class T> struct traits {
    /// Primary traits yes
    struct yes {};
};
/// Explicit traits
template<> struct traits<app::widget> {
    /// Explicit traits yes
    struct yes {};
};
/// A
struct A {};
/// B
struct B {};
/// Primary pick
template<class T> struct pick {
    /// Primary pick yes
    struct yes {};
};
/// Pick of A
template<> struct pick<A> {
    /// A yes
    struct yes {};
};
/// Pick of B
template<> struct pick<B> {
    /// B yes
    struct yes {};
};
/// Primary box
template<class T> struct box {
    using value_type = A;
    /// In the primary box, `value_type` is `A`: @ref pick<value_type>::yes
    void f();
};
/// Partial box
template<class T> struct box<T*> {
    using value_type = B;
    /// In the partial box, `value_type` is `B`: @ref pick<value_type>::yes
    void g();
};
/// In lib, `alloc` is `lib::alloc`, so this is the partial: @ref lib::is_spec<lib::alloc<int>, alloc>::yes
void in_lib();
}
namespace app {
/// App alloc
template<class T> struct alloc {};
/// App widget
struct widget {};
/// In app, the same text names `app::alloc`, so this is the primary: @ref lib::is_spec<lib::alloc<int>, alloc>::yes
void in_app();
/// A leading `::` still reads `alloc` in app, so this is the primary: @ref ::lib::is_spec<lib::alloc<int>, alloc>::yes
void from_global();
/// `widget` in app is not `lib::app::widget`, so this is the primary: @ref lib::traits<widget>::yes
void app_widget();
/// `lib::app::widget` is the explicit specialization: @ref lib::traits<lib::app::widget>::yes
void lib_widget();
}
