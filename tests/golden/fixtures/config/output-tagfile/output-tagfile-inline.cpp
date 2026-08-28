// The tagfile of an inline namespace, for the three settings of
// inline-namespace-members. The namespaces that are not inline hold a type of
// the same name as the type of the inline one, so that the tagfile shows
// which name the namespace around them lists, and which compound has the
// page. The round-trip fixtures config/input-tagfiles/mrdocs-inline/ read the
// tagfiles back.

namespace lib {

/// A namespace that is not inline.
namespace v1 {

/// A type of the namespace that is not inline.
struct widget
{
};

} // namespace v1

/// A namespace that is not inline.
namespace v2 {

/// A type of the namespace that is not inline.
struct widget
{
};

} // namespace v2

/// The inline namespace.
inline namespace v3 {

/// A type of the inline namespace.
struct widget
{
};

/// An inline namespace inside the inline namespace.
inline namespace nested {

/// A type of the nested inline namespace.
struct x
{
};

} // namespace nested

} // namespace v3

} // namespace lib
