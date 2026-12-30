namespace lib {

struct scale_t
{
    /** Scale a value

        @param x The value.
        @return The scaled value.
    */
    static constexpr double
    operator()(double x)
    {
        return 2 * x;
    }
};

/** Scale a value
*/
inline constexpr scale_t scale{};

struct convert_t
{
    /** Convert an integer
    */
    static double
    operator()(int x);

    /** Convert a character
    */
    double
    operator()(char x) const;
};

/** Convert a value

    Only one overload is static, and both are documented.
*/
inline constexpr convert_t convert{};

} // namespace lib
