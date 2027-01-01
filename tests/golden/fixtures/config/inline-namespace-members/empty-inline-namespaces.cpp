// Empty inline namespaces, one of them without documentation and the other
// one with it: this file is the source of three fixtures that differ only in
// the inline-namespace-members setting.

namespace lib {

/// A type of the namespace around the inline namespaces.
struct a {};

// The inline namespace of the library: it has no members and it is not
// documented, so it is removed like any other namespace with no members and
// no documentation.
inline namespace v3 {}

/// The inline namespace of the library: it has no members either, and it is
/// documented, so it is kept like any other documented namespace.
inline namespace v4 {}

} // namespace lib
