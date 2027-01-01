#include "forms.hpp"

namespace lib {

/** Overload sets and overloads.

    The set @ref lib::f. The exact overloads @ref f(int), @ref f(double)
    and @ref f(). One spelled differently, @ref f(int,const char*). With no
    overload of that kind the closest one is taken: @ref f(char), and
    for the wrong number of parameters @ref f(int,int,int) gets the set.
*/
void
overloads();

/** Class templates and their specializations.

    The primary @ref box, an explicit specialization @ref box<int>, a
    partial specialization @ref box<T*> and a member of a specialization
    @ref box<int>::get_int. Arguments that match no specialization:
    @ref box<long>. An alias template, @ref box_alias.
*/
void
templates();

/** Function templates.

    The set @ref g, an explicit specialization @ref g<int> and other
    arguments @ref g<double>. A member template @ref widget::mt and
    @ref widget::mt<int>.
*/
void
function_templates();

/** Special members and qualifiers.

    The constructors @ref widget::widget and @ref widget::widget(int), the
    destructor @ref widget::~widget. By qualifier: @ref widget::h() const,
    @ref widget::h() volatile, @ref widget::r() &, @ref widget::r() &&
    and @ref widget::n() noexcept.
*/
void
qualifiers();

/** Operators and conversions.

    The comparison @ref widget::operator== and the call operator
    @ref widget::operator(). The overload @ref widget::operator+=(double).
    The conversions @ref widget::operator bool and
    @ref widget::operator int.
*/
void
operators();

/** Nested symbols and enumerations.

    A nested class member @ref widget::nested::deep. A scoped enumerator
    @ref widget::color::red. An unscoped one through its enumeration,
    @ref widget::plain::two, and without it, @ref widget::one. Data and
    an alias member: @ref widget::data and @ref widget::value_type.
    An inherited member, @ref widget::inherited.
*/
void
members();

/** Aliases and variables.

    Members through an alias, @ref widget_alias::h, and through a typedef,
    @ref widget_td::nested. A variable, @ref var.
*/
void
aliases();

/** Namespaces.

    A class in the inline namespace, without it, @ref gadget, and with it,
    @ref v2::gadget and @ref lib::v2::gadget::run. A nested namespace,
    @ref detail::helper. Qualified from the global namespace,
    @ref ::lib::widget.
*/
void
namespaces();

/** A class that derives from a specialization no specialization names.

    Naming it in the corpus does not hide the specializations of the
    inline namespace: @ref fm<tag_a>::fa, @ref fm<tag_b>::fb, @ref fm<tag_a>
    and @ref v2::fm<tag_b>::fb.
*/
struct user_fm : fm<int>
{
};

} // lib

/** Names written outside the namespace.

    @ref lib::widget, @ref lib::f(int) and @ref lib::v2::gadget.
*/
void
outside();

class scope_test : public lib::widget
{
public:
    /** Names written inside a class that derives from the library's.

        @ref h, @ref nested, @ref color::red and @ref one.
        Outward, @ref lib::f(int) and @ref lib::widget.
    */
    void
    member();
};
