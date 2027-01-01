// The overloads of a function, in the namespace around an inline namespace
// and in the inline namespace itself: this file is the source of three
// fixtures that differ only in the inline-namespace-members setting.

namespace lib {

/// A function of the namespace around the inline namespace.
void
f(int);

/// The inline namespace of the library: its members are members of `lib`
/// too.
inline namespace v3 {

/// An overload of the function of the same name.
void
f(double);

/// An overload of the function of the same name.
void
f(char);

/// A function of the inline namespace.
void
g();

} // namespace v3

} // namespace lib
