namespace lib {
template<class T>
struct box
{
    struct inner {};
};

template<class T>
struct box<T*>
{
    struct inner {};
};
}

/** A signature that names members of class template instantiations.

    The tagfile lists the primary template and the partial specialization
    `lib::box<T*>`, each with its own `inner`. In a signature, a member of
    an instantiation links to the member of the specialization the
    arguments select: `lib::box<int*>::inner` links to the member of the
    partial specialization, and `lib::box<long>::inner` links to the member
    of the primary template.
*/
void
sig(lib::box<long>::inner l, lib::box<int*>::inner p);

/** References to class template instantiations.

    A reference takes the specialization its arguments select, as a
    signature does: @ref lib::box<int*> is the partial specialization and
    @ref lib::box<long> is the primary template. The same holds for their
    members: @ref lib::box<int*>::inner is the member of the partial
    specialization and @ref lib::box<long>::inner is the member of the
    primary template.
*/
void
refs();
