namespace lib {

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

/** Scale a value
*/
[[deprecated("Use `twice` instead")]]
inline constexpr scale_t scale{};

/** Scale a value, perhaps
*/
[[maybe_unused]]
inline constexpr scale_t maybe_scale{};

struct halve_t
{
    /** Halve a value

        @param x The value.
        @return Half the value.
    */
    [[nodiscard, deprecated("Halve it yourself")]]
    constexpr double
    operator()(double x) const
    {
        return x / 2;
    }
};

/** Halve a value

    Both the variable and its `operator()` are deprecated, and a compiler
    warns about each, so both messages are kept.
*/
[[deprecated("Use a division instead")]]
inline constexpr halve_t halve{};

/** Halve a value

    An attribute that is the same on both appears once.
*/
[[deprecated("Halve it yourself")]]
inline constexpr halve_t half{};

struct negate_t
{
    /** Negate a value

        @param x The value.
        @return The opposite value.
    */
    [[nodiscard("The value itself doesn't change")]]
    double
    operator()(double x) const;
};

[[nodiscard("Use the result")]]
inline double
negate_t::
operator()(double x) const
{
    return -x;
}

/** Negate a value

    The attributes of the `operator()` are left as they are, though the
    same one appears on two declarations, with different arguments.
*/
inline constexpr negate_t negate{};

struct convert_t
{
    /** Convert an integer
    */
    double
    operator()(int x) const;

    /** Convert a character
    */
    double
    operator()(char x) const;
};

/** Convert a value

    Every overload is deprecated, and so is the overload set.
*/
[[deprecated("Use a cast instead")]]
inline constexpr convert_t convert{};

template<typename T>
struct absolute_t
{
    /** The absolute value

        @param x The value.
        @return The absolute value.
    */
    T
    operator()(T x) const;
};

/** The absolute value
*/
template<typename T>
[[deprecated("Use `abs` instead")]]
inline constexpr absolute_t<T> absolute{};

} // namespace lib
