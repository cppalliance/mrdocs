namespace lib {
template<bool B, class T = void> struct enable_if {};
template<class T> struct enable_if<true, T> { using type = T; };
template<bool B, class T = void> using enable_if_t = typename enable_if<B, T>::type;
template<class T> struct is_integral { static constexpr bool value = false; };
template<> struct is_integral<int> { static constexpr bool value = true; };

template<class T, class Char = char, class Enable = void>
struct formatter
{
    void primary_only();
};

template<class T, class Char>
struct formatter<T, Char, enable_if_t<is_integral<T>::value>>
{
    void integral_only();
};

template<class Char>
struct formatter<Char const*, Char>
{
    void cstr_only();
};

template<class T> concept integral_like = __is_integral(T);

template<class T> struct k5 { void prim(); };
template<integral_like T> struct k5<T*> { void intptr(); };

template<class T> struct opt {};
template<class T> struct hasher { void prim(); };
template<integral_like T> struct hasher<opt<T>> { void intopt(); };

template<class T, integral_like auto N> struct k6 { void prim(); };
}
