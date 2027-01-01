// A member the extraction filters call implementation-defined, in an inline
// namespace: this file is the source of three fixtures that differ only in
// the inline-namespace-members setting.
//
// The filters name the member `lib::impl`, which is the name the namespace
// around the inline namespace gives it.

namespace lib {

/// A type of the namespace around the inline namespace.
struct a {};

// The inline namespace of the library: every member of it is
// implementation-defined, so the namespace is too.
inline namespace v3 {

/// A type the library does not document.
struct impl {};

} // namespace v3

} // namespace lib
