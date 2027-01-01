#include "lib.hpp"

class gwidget;

namespace lib {

inline namespace v2 {

struct shared;

} // namespace v2

namespace sockets {

class acceptor;

} // namespace sockets

class pane;

enum class hue : int;

/** The widget this file draws, declared here for its parameters. */
class dwidget;

class QWidget;
class QPaintDevice;
class QDialog;

/** A documented forward declaration of a class of the library with a base
    that this file does not declare. Its page lists the members the base gives
    it and the classes derived from it.
*/
class QFrame;

/** A documented forward declaration of a class of the library, whose nested
    type and member this file names. */
class Gadget4;

class Ov;

} // namespace lib

namespace lib::fwdonly {

class holder;

} // namespace lib::fwdonly

/** Forward-declared classes of the library, @ref gwidget::show and
    @ref lib::shared::lib_only, and the classes themselves, @ref gwidget and
    @ref lib::shared. The enumeration declared without its enumerators,
    @ref lib::hue and @ref lib::hue::cool, and a member of the class with a
    doc comment, @ref lib::dwidget::draw.
*/
void
forward_declared();

namespace app15 {

using lib::shared;

/** Through a using-declaration of a forward-declared class,
    @ref shared::lib_only.
*/
void
through_forward_declared_using();

} // namespace app15

namespace app17 {

class mywidget : public gwidget
{
};

class myshared : public lib::shared
{
};

class mywidget2 : public mywidget
{
};

class myshared2 : public myshared
{
public:
    void own();
};

class myshared3 : public myshared2
{
};

using SharedAlias = myshared3;

/** Through classes derived from forward-declared classes of the library,
    @ref mywidget::show and @ref myshared::lib_only, and through the classes
    derived from those, @ref mywidget2::show, @ref myshared2::lib_only,
    @ref myshared3::lib_only and the alias @ref SharedAlias::lib_only.
*/
void
through_forward_declared_bases();

} // namespace app17

namespace app18 {

struct order;

} // namespace app18

namespace lib {

template<>
struct us<Node>;

template<>
struct nest<lib::nest<char>>;

} // namespace lib

/** Specializations the library defines and this file declares only,
    @ref lib::us<lib::Node>::a and @ref lib::nest<lib::nest<char>>::bb.
*/
void
declared_specializations();

namespace app19 {

class mya : public lib::sockets::acceptor
{
public:
    using lib::sockets::acceptor::accept;
    void accept(int);
};

class myb : public lib::sockets::acceptor
{
};

/** A parameter that names a nested type of a forward-declared class. */
void
take(lib::pane::kind k);

/** Through a using-declaration of a member of a forward-declared class and
    through a nested type, @ref myb::options,
    @ref lib::sockets::acceptor, @ref lib::sockets::acceptor::options,
    @ref lib::sockets::acceptor::accept, @ref lib::pane, @ref lib::pane::kind,
    @ref lib::pane::kind::k and @ref lib::pane::show_pane.
*/
void
through_using_and_nested();

} // namespace app19

namespace app20 {

class MyWidget : public lib::QWidget
{
public:
    lib::QWidget::Geometry
    geometry() const;
};

class Other : public lib::QWidget
{
};

class Plain : public lib::QDialog
{
};

class MyFrame : public lib::QFrame
{
};

/** Through forward-declared classes of the library, the members they
    inherit, @ref lib::QWidget::show, @ref lib::QWidget::depth and
    @ref lib::QWidget::connect, a forward-declared base,
    @ref lib::QPaintDevice and @ref lib::QPaintDevice::depth, and a member
    of a nested class, @ref lib::QWidget::Geometry::width and
    @ref lib::QDialog::Geometry::width. Through classes derived from them,
    @ref MyWidget::show, @ref MyWidget::Geometry::width,
    @ref Other::Geometry::width, @ref Plain::exec, @ref Plain::show and
    @ref Plain::depth. Through a documented forward declaration, the member
    of its base, @ref lib::QFrame::connect, and its own,
    @ref lib::QFrame::frame. The hidden friends of that base,
    @ref lib::swap(QObject&, QObject&) and
    @ref lib::operator==(QObject const&, QObject const&), stay plain text:
    the corpus matches a friend only as an excluded symbol with no page, and
    that match hides the tagfile's entry. A namespace that
    holds only forward declarations, @ref lib::fwdonly, and the class
    declared in it, @ref lib::fwdonly::holder.
*/
void
through_qt_style();

} // namespace app20

namespace app21 {

/** A parameter that names a nested type of a documented forward declaration. */
void
h(lib::Gadget4::Inner);

class MyG4 : public lib::Gadget4
{
public:
    using lib::Gadget4::g;
};

class MyOv : public lib::Ov
{
public:
    using lib::Ov::f;
};

/** The nested type and the member of a documented forward declaration,
    @ref lib::Gadget4::Inner and @ref lib::Gadget4::g, which a signature and
    a using-declaration name, and the overload set of a member that a
    using-declaration names, @ref lib::Ov::f.
*/
void
through_dependency_members();

} // namespace app21

namespace app22 {

/** Types that a partial specialization of a library template selects:
    a pattern with a non-type parameter, a specialization of one template as
    the argument of another and a non-type parameter that depends on the
    first argument.
*/
void
partials(
    lib::parr<int*, 3> c,
    lib::psize<lib::parr<int, 3>> d,
    lib::pty<lib::phasty*, 1> g);

/** References to the members of those partial specializations,
    @ref lib::parr<int*, 3>::ptr, @ref lib::psize<lib::parr<int, 3>>::ofarr
    and @ref lib::pty<lib::phasty*, 1>::ptr.
*/
void
partial_members();

} // namespace app22
