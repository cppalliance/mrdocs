/// A box of one value.
template <class T>
struct box {};

template <class T>
struct box<T*> {};

/** Take a box of a pointer.

    The specialization for pointers has no documentation, so the type of the
    parameter names the primary template.
*/
void
take(box<char*>);
