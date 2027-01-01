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
    /// Yes
    struct yes {};
};
}
namespace app {
/// App alloc
template<class T> struct alloc {};
/// App alloc picks the primary: @ref lib::is_spec<lib::alloc<int>, alloc>::yes
void app_alloc();
/// Library alloc picks the partial: @ref lib::is_spec<lib::alloc<int>, lib::alloc>::yes
void lib_alloc();
/// The template: @ref lib::is_spec<lib::alloc<int>, alloc>
void the_template();
}
