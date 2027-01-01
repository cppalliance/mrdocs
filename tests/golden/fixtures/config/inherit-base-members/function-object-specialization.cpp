/// App.
namespace app {

/// A call wrapper.
template<class T>
struct fn_t
{
    /// Calls with one argument.
    int operator()(T) const;
};

template<>
struct fn_t<char>
{
    void operator()(char, char) const;
};

/// A function object.
inline constexpr fn_t<char> cpo{};

/// An alias of an explicit specialization that is not extracted.
using X = fn_t<char>;

/** A reference through the alias.

    @ref X::operator()
*/
void f();

}
