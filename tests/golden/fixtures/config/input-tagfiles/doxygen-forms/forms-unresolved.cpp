#include "forms.hpp"

namespace lib {

/** Names that no lookup finds.

    A scoped enumerator without its enumeration, @ref widget::red. Lookup
    does not go into the scopes below the one it starts from, so
    @ref helper and @ref nested are not found from here, and a name nobody
    documents, @ref missing, is not either.
*/
void
unresolved();

} // lib
