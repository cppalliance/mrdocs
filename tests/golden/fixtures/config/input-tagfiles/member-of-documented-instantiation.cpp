namespace lib {
/// A box.
template <class T>
struct box
{
    /// The inside of a box.
    struct inner {};

    /// An int inside.
    void put(int);
    /// A double inside.
    void put(double);
};
}

/** Refers to @ref lib::box<char>::inner and @ref lib::box<char>::put. */
void
f(lib::box<char>::inner);

/// A friend of the overloads.
struct friendly
{
    friend void lib::box<char>::put(int);
};
