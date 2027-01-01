// Declarations outside an inline namespace that have the name of one of its
// members. Some of them declare the same symbol, and others a new one.

namespace app {

inline namespace abi {

/// Not in the output: `app::widget()` is ambiguous in a program.
void widget();

/// Declared in the inline namespace and defined outside it.
void gadget();

namespace inner {
/// Declared in both openings of `inner`, which are one namespace.
void helper();
}

} // namespace abi

/// Another function, and not a redeclaration of the one in `abi`.
void widget();

namespace inner {
void helper();

/// Declared only in the second opening of `inner`.
void other();
}

} // namespace app

void app::gadget() {}
