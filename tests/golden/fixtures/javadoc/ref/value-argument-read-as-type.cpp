namespace lib {
/// Widget
struct widget {};
/// Traits
template<class T> struct is_small {
    static constexpr bool value = true;
    static constexpr bool get() { return true; }
    /// Member template
    template<class U> struct in { static constexpr bool value = true; };
};
constexpr bool flag = true;
/// An alias of the widget
using gadget = widget;
/// Primary box
template<bool B, class T> struct box {};
/// A member of a class, which reads as a type
template<> struct box<is_small<widget>::value, int> {};
/// A conjunction, which declares no type
template<> struct box<is_small<int>::value && flag, char> {};
/// A call, which reads as a function type
template<> struct box<is_small<int>::get(), long> {};
/// A member of a member template
template<> struct box<is_small<int>::template in<int>::value, float> {};
/// A member of a class written with an alias
template<> struct box<is_small<gadget>::value, short> {};
/// A trait that inherits its value
template<class T> struct inherits : is_small<T> {};
/// A member a class inherits, written with an alias
template<> struct box<inherits<gadget>::value, unsigned> {};
/// A trait with an enumerator
template<class T> struct is_tiny { enum { value = 1 }; };
/// An enumerator of an unnamed enumeration
template<> struct box<is_tiny<widget>::value, signed char> {};
/// Enumerations of a template
template<class T> struct hold { enum class E { z }; };
/// Primary pick
template<hold<widget>::E V, class T> struct pick {};
/// An enumerator of a scoped enumeration
template<> struct pick<hold<widget>::E::z, int> {};
/// A box with a default argument
template<bool B, class T = void> struct dflt {};
/// The default argument written out
template<> struct dflt<is_small<int>::template in<int>::value, void> {};

/// @ref box<is_small<widget>::value, int>
void member_value();
/// @ref box<is_small<int>::value && flag, char>
void conjunction();
/// @ref box<is_small<int>::get(), long>
void call();
/// @ref box<is_small<int>::template in<int>::value, float>
void member_of_member_template();

// Each overload below has a sibling that differs in the nested value only
void g(box<false, int>);
void g(box<is_small<int>::get(), long>);
void h(box<false, int>);
void h(box<is_small<widget>::value, int>);
void i(box<false, char>);
void i(box<is_small<int>::value && flag, char>);
void j(box<false, float>);
void j(box<is_small<int>::template in<int>::value, float>);

/// @ref g(box<is_small<int>::get(), long>)
void nested_call();
/// @ref h(box<is_small<widget>::value, int>)
void nested_member_value();
/// @ref i(box<is_small<int>::value && flag, char>)
void nested_conjunction();
/// @ref j(box<is_small<int>::template in<int>::value, float>)
void nested_member_of_member_template();
/// @ref box<is_small<gadget>::value, short>
void alias_value();
/// @ref box<inherits<gadget>::value, unsigned>
void inherited_value();
/// @ref box<is_tiny<widget>::value, signed char>
void enumerator_value();
/// @ref pick<hold<widget>::E::z, int>
void scoped_enumerator_value();
/// @ref dflt<is_small<int>::template in<int>::value, void>
void default_written_out();
}
