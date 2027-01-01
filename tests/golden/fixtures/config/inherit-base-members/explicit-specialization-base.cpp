namespace lib {
template<class T>
struct box
{
    void primary_only();
};

template<>
struct box<char>
{
    void spec_only();
};
}

/** A class that derives from an explicit specialization that is not extracted.

    The class inherits the members of the specialization, and none of the
    primary template.
*/
struct mine
    : lib::box<char>
{
};
