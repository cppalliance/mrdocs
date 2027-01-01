#include "uncertain-specialization.hpp"

/** References to a library template whose specializations are selected by
    `enable_if` or by a type the arguments only share a shape with.

    In a signature, Clang picks the specialization. MrDocs cannot tell which
    one a reference names, so each reference links to the primary template: @ref lib::formatter<int>,
    @ref lib::formatter<char const*> and @ref lib::formatter<double>. A member
    of such a name is looked up in the primary template, so
    @ref lib::formatter<int>::primary_only links and
    @ref lib::formatter<int>::integral_only has no link.
*/
void
sig(lib::formatter<int> a, lib::formatter<char const*> b);

/** A partial specialization whose template parameter has a type-constraint
    may or may not apply, as a `requires` clause does, so a name with
    arguments the pattern fits links to the primary template:
    @ref lib::k5<double*>, @ref lib::k5<double*>::prim,
    @ref lib::hasher<lib::opt<double>> and
    @ref lib::hasher<lib::opt<double>>::prim.
*/
void
constrained(lib::k5<double*> a, lib::hasher<lib::opt<double>> b);
