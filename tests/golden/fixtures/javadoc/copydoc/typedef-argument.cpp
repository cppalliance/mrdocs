namespace lib {
/// Widget
struct widget {};
using handle = widget;
/// Alloc
template<class T> struct alloc {};
/// Color
enum class color { red, green };

/// Primary trait
template<class T> struct trait {
    /// Primary f
    void f();
};
/// Widget trait
template<> struct trait<widget> {
    /// Widget f
    void f();
};
/// Int trait
template<> struct trait<int> {
    /// Int f
    void f();
};

/// Primary handle trait
template<class T> struct htrait {
    /// Primary h
    void f();
};
/// Handle trait
template<> struct htrait<handle> {
    /// Handle h
    void f();
};

/// Primary is_spec
template<class T, template<class> class U> struct is_spec {
    /// Primary s
    void f();
};
/// Partial is_spec
template<template<class> class U, class A> struct is_spec<U<A>, U> {
    /// Partial s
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

/// @copydoc htrait<handle>::f
void copy_handle();
/// See @ref htrait<handle>::f
void ref_handle();
/// @copydoc vtrait<color::red>::f
void copy_red_in_lib();
/// See @ref vtrait<color::red>::f
void ref_red_in_lib();
}

namespace app {
using widget = lib::widget;
using AW = lib::alloc<int>;
using I = int;
template<class T> using A2 = lib::alloc<T>;

/// @copydoc lib::trait<widget>::f
void copy_typedef();
/// See @ref lib::trait<widget>::f
void ref_typedef();
/// @copydoc lib::trait<I>::f
void copy_fundamental();
/// See @ref lib::trait<I>::f
void ref_fundamental();
/// @copydoc lib::is_spec<AW, lib::alloc>::f
void copy_specialization_typedef();
/// See @ref lib::is_spec<AW, lib::alloc>::f
void ref_specialization_typedef();
/// @copydoc lib::is_spec<A2<int>, lib::alloc>::f
void copy_alias_template();
/// See @ref lib::is_spec<A2<int>, lib::alloc>::f
void ref_alias_template();
/// @copydoc lib::vtrait<lib::color::red>::f
void copy_red_in_app();
/// See @ref lib::vtrait<lib::color::red>::f
void ref_red_in_app();
}
