namespace lib {
/** A base. */
struct base
{
    /** A member marked see-below. @seebelow */
    void f();
};

/** A class that inherits the member. */
struct derived : base {};
}
