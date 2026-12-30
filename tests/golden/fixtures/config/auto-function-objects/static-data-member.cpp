struct scale_t
{
    /** Scale a value

        @param x The value.
        @return The scaled value.
    */
    constexpr double
    operator()(double x) const
    {
        return 2 * x;
    }
};

/** Operations on values
*/
struct ops
{
    /** Scale a value

        As a static data member, it is called without an object of the
        class, as a static member function is.
    */
    static constexpr scale_t scale{};

    /** Halve a value

        @param x The value.
        @return Half the value.
    */
    static double
    halve(double x);
};

/** Scale a value

    `extern` says that this isn't a definition, which means nothing on a
    function.
*/
extern scale_t const scale;
