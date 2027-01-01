#include "lib.hpp"

namespace user {

struct u1 : lib::us<lib::Node>
{
};

struct u4 : lib::us<const lib::Node*>
{
};

struct u5 : lib::us<lib::wrapper<int>>
{
};

template<class T>
using ualias = lib::us<T>;

struct u6 : ualias<lib::Node>
{
};

using u7 = lib::us<lib::Node>;

struct u8 : lib::dmi<const lib::Node*>
{
};

struct u9 : lib::us_alias<lib::Node>
{
};

/** Bases and aliases that name specializations of the library with its
    namespace spelled out.

    An explicit specialization, @ref u1::a, one on a pointer to a const
    class, @ref u4::d and @ref u8::cn, a partial specialization whose
    pattern names a template of the library, @ref u5::w, through an alias,
    @ref u7::a, and through alias templates, @ref u6::a and @ref u9::a.
*/
void
through_library();

} // namespace user

namespace app {

using LN = lib::Node;

struct v2 : lib::sn<LN>
{
};

namespace inner {

struct v23 : lib::sn<LN>
{
};

} // namespace inner

struct y7 : lib::sn_alias<LN>
{
};

struct z2 : lib::dsa<lib::Node>
{
};

struct v20 : lib::tup_alias<int>
{
};

template<int N>
using ia = lib::arr<int, N>;

struct v6 : ia<3>
{
};

struct y4 : lib::arr3<3>
{
};

} // namespace app

namespace app2 {

using namespace lib;

struct w1 : sn<Node>
{
};

} // namespace app2

namespace app3 {

struct Node
{
};

struct y1 : lib::sn<Node>
{
};

struct y2 : lib::sn_alias<Node>
{
};

} // namespace app3

namespace app {

/** Bases whose arguments name a type through an alias, a using-directive
    and a nested namespace.

    An alias as the argument, @ref v2::sa and @ref inner::v23::sa, through
    an alias template, @ref y7::sa, an alias template that names a nested
    namespace, @ref z2::dn, a pack, @ref v20::one, and a value, @ref v6::three
    and @ref y4::three. With a using-directive, @ref app2::w1::sa. A type of
    this corpus named like the library's, as in @ref app3::y1 and
    @ref app3::y2, is not the specialization's argument.
*/
void
through_user_namespaces();

} // namespace app

namespace nsa {

namespace L = lib;
namespace LD = lib::detail;

struct n1 : L::sn<L::Node>
{
};

struct n2 : lib::sn<L::Node>
{
};

struct n3 : LD::ds<lib::Node>
{
};

using LS = L::sn<L::Node>;
using LS2 = LS;

struct u1 : lib::wra<lib::sn<lib::Node>>
{
};

struct u3 : lib::tra<lib::sn<int>>
{
};

} // namespace nsa

namespace nsu {

using lib::sn;

struct w3 : sn<lib::Node>
{
};

} // namespace nsu

namespace nst {

using namespace lib;

template<class Node>
struct t2 : pw<Node>
{
};

} // namespace nst

namespace app {

/** Bases written through names of this corpus.

    A namespace alias, @ref nsa::n1::sa, @ref nsa::n2::sa and
    @ref nsa::n3::dn, an alias and an alias of an alias, @ref nsa::LS::sa and
    @ref nsa::LS2::sa, a using-declaration, @ref nsu::w3::sa, a template
    parameter named like a type of the library, @ref nst::t2::pprim, and an
    alias template given a specialization, @ref nsa::u1::wspec and
    @ref nsa::u3::tspec.
*/
void
through_aliased_names();

} // namespace app

namespace app11 {

struct k1 : lib::net::os<lib::Node>
{
};

struct k2 : lib::os2<lib::Node>
{
};

using K5 = lib::net::os<lib::Node>;

/** Names the library declares for something in another namespace.

    A member of a base through the namespace alias, @ref k1::oa, through the
    using-declaration, @ref k2::o2a, and through an alias, @ref K5::oa. The
    names themselves, @ref lib::net and @ref lib::oplain, and a member of
    the class a using-declaration names, @ref lib::oplain::op.
*/
void
through_library_aliases();

} // namespace app11

namespace app12 {

/** Through the chain of namespace aliases, @ref lib::na::o::m,
    @ref lib::nb::o::m, @ref lib::nc::o::m, @ref lib::o::m and @ref lib::nb.

    Through a using-declaration of the class, @ref lib::D::g(int),
    @ref lib::D::g(double), @ref lib::D::g, @ref lib::D::Nested::nm,
    @ref lib::P::g, @ref lib::P::g(int) and @ref lib::P::Nested::nm.

    Through a using-declaration of an enumeration, @ref lib::SE::s2.
*/
void
through_using_members();

} // namespace app12

namespace app13 {

using lib::cursor;
using lib::level;

namespace LT = libns;

/** Through using-declarations of a class, @ref cursor::move and
    @ref cursor::mark::set, and of an enumeration, @ref level::high.
    Through a namespace alias, @ref LT::thing and @ref LT::thing::m.
*/
void
through_using_declarations();

} // namespace app13

namespace app4 {

using lib::box;

struct b1 : lib::lbox<double>
{
};

using b2 = lib::dbox2;

/** Aliases and bases that name a class template with arguments, which the
    library has specializations of.

    The primary template stands for an argument list that matches none of
    them, through alias templates and aliases, @ref lib::lbox::v,
    @ref lib::lbox::inner::deep, @ref lib::dbox::v and
    @ref lib::dbox2::inner::deep, through bases, @ref lib::dd::v and
    @ref lib::td::v, and through the base of a member class, @ref lib::de::deep.
    An argument list that spells a default argument the specialization does
    not, @ref lib::sintv::from_int and @ref lib::dsintv::from_int. One that
    matches a partial specialization, @ref lib::pd::get_ptr, and the injected
    name inside it, @ref lib::box<int*>::self::get_ptr. Through our own
    aliases, @ref b1::v and @ref b2::inner::deep.
*/
void
through_template_arguments();

/** Defaults that name an earlier parameter, and specializations with no
    arguments.

    A default that names the first parameter, @ref lib::dhs::hptr. One that
    names it alone, @ref lib::dpi::same. The specialization with no arguments,
    @ref lib::dtl0::empty, is not the primary template, @ref lib::dtl::prim
    and @ref lib::atl::prim.
*/
void
defaults_and_empty_arguments();

} // namespace app4

namespace app5 {

/** Explicit specializations that overload one name.

    Each specialization of @ref lib::twin has overloads of its own:
    @ref lib::twin<int>::f, @ref lib::twin<int>::f(char),
    @ref lib::twin<char>::f and @ref lib::twin<char>::f(char).
*/
void
twins();

} // namespace app5
