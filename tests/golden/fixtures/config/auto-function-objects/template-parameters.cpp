template<typename T>
concept Number = requires(T t) { t + t; };

template<typename To>
struct convert_t
{
    /** Convert a value

        @tparam From The type of the value.
        @param x The value.
        @return The converted value.
    */
    template<typename From>
    To
    operator()(From const& x) const;
};

/** Convert a value

    @tparam To The type to convert to.
*/
template<typename To>
inline constexpr convert_t<To> convert{};

template<typename To>
struct round_t
{
    /** Round a value

        @tparam From The type of the value.
        @param x The value.
        @return The rounded value.
    */
    template<typename From>
        requires Number<From> || (sizeof(From) == 1)
    To
    operator()(From const& x) const;
};

/** Round a value

    Both template heads have constraints, which are disjunctions.

    @tparam To The type to round to.
*/
template<typename To>
    requires Number<To> or (sizeof(To) == 1)
inline constexpr round_t<To> round{};

/** Round a value

    There is a line break before the `or`.

    @tparam To The type to round to.
*/
template<typename To>
    requires Number<To>
        or (sizeof(To) == 1)
inline constexpr round_t<To> round_down{};

/** Round a value

    There are no spaces around the `or`.

    @tparam To The type to round to.
*/
template<typename To>
    requires (Number<To>)or(sizeof(To) == 1)
inline constexpr round_t<To> round_up{};

template<typename To>
struct parse_t
{
    /** Parse a value

        @param x The value.
        @return The parsed value.
    */
    To
    operator()(auto const& x) const;
};

/** Parse a value

    The template parameter of the `operator()` is unnamed.

    @tparam To The type to parse to.
*/
template<typename To>
inline constexpr parse_t<To> parse{};

struct show_t
{
    /** Show an integer
    */
    void
    operator()(int x) const;

    /** Show a value

        @tparam T The type of the value.
    */
    template<typename T>
    void
    operator()(T const& x) const;
};

/** Show a value

    This `@tparam` isn't about a template parameter of the variable, so the
    overload for integers doesn't get it.

    @tparam T The type of the value.
*/
inline constexpr show_t show{};

struct print_t
{
    /** Print a value

        @tparam T The type of the value.
        @param x The value.
    */
    template<typename T>
    void
    operator()(T const& x) const;
};

/** Print a value

    Only the `operator()` is a template.
*/
inline constexpr print_t print{};
