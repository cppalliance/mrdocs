// A namespace and a type that share their names with a namespace and a type
// of an inline namespace: this file is the source of three fixtures that
// differ only in the inline-namespace-members setting. With `keep` and
// `copy` they are four symbols. With `move`, only the two of `lib` are in the
// output.

namespace lib {

/// A namespace of the namespace around the inline namespace.
namespace detail {

/// A type of the namespace around the inline namespace.
struct a {};

} // namespace detail

/// A type of the namespace around the inline namespace.
struct widget {};

/// The inline namespace of the library: its members are members of `lib`
/// too.
inline namespace v3 {

/// A namespace of the inline namespace. It has the name of the namespace of
/// the namespace around it, and it is not that namespace.
namespace detail {

/// A type of `lib::v3::detail`, and not of `lib::detail`.
struct b {};

} // namespace detail

/// A type of the inline namespace. It has the name of the type of the
/// namespace around it, and it is not that type.
struct widget {};

} // namespace v3

} // namespace lib
