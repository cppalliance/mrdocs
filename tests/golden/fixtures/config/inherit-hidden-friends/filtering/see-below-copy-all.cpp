namespace lib {

/** A base with a hidden friend. */
struct base {
    /** A friend marked see-below. @seebelow */
    friend void reset(base&) {}
};

/** A see-below class that inherits the friend. @seebelow */
struct quiet : base {};

/** A class that gets a copy of the friend, which stays see-below. */
struct loud : base {};

/** A CRTP base. */
template <class D>
struct comparable {
    /** A friend that already names the derived class. @seebelow */
    friend bool operator==(D const&, D const&) { return true; }
};

/** A class that references the friend of its base. */
struct id : comparable<id> {};

/** A see-below template base. @seebelow */
template <class T>
struct tagged {
    /** A friend that names a specialization of its class. */
    friend void touch(tagged<T>&) {}
};

/** A class whose copy of the friend keeps the specialization. */
struct label : tagged<int> {};

}
