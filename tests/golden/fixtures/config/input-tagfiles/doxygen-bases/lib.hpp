namespace lib {

struct Node
{
};

template<class T>
struct wrapper
{
};

template<class T>
struct box
{
    T v;
    struct inner
    {
        void deep();
    };
};

template<class T>
struct box<T*>
{
    T* get_ptr();
    using self = box;
};

template<class T>
using lbox = box<T>;

using dbox = box<double>;
using dbox2 = dbox;

struct dd : box<double>
{
};

template<class T>
struct td : box<T>
{
};

struct pd : box<int*>
{
};

struct de : box<double>::inner
{
};

template<class T, class Enable = void>
struct ser
{
    void generic();
};

template<>
struct ser<int>
{
    void from_int();
};

using sintv = ser<int, void>;

struct dsintv : ser<int, void>
{
};

template<class T>
struct hash
{
};

template<class T, class H = hash<T>>
struct hs
{
    void prim();
};

template<class T>
struct hs<T*>
{
    void hptr();
};

struct dhs : hs<int*>
{
};

template<class T, class U = T>
struct pr
{
    void g();
};

template<class T>
struct pr<T, T>
{
    void same();
};

struct dpi : pr<int>
{
};

template<class... Ts>
struct tl
{
    void prim();
};

template<>
struct tl<>
{
    void empty();
};

struct dtl : tl<int, char>
{
};

struct dtl0 : tl<>
{
};

using atl = tl<int>;

template<class T>
struct twin;

template<>
struct twin<int>
{
    void f(int);
    void f(char);
};

template<>
struct twin<char>
{
    void f(int);
    void f(char);
};

template<class T>
struct us
{
    void prim();
};

template<>
struct us<Node>
{
    void a();
};

template<>
struct us<const Node*>
{
    void d();
};

template<class T>
struct us<wrapper<T>>
{
    void w();
};

template<class T>
using us_alias = us<T>;

template<class T>
struct dmi
{
    void prim();
};

template<>
struct dmi<const Node*>
{
    void cn();
};

template<class T>
struct sn
{
    void sprim();
};

template<>
struct sn<Node>
{
    void sa();
};

template<class T>
using sn_alias = sn<T>;

namespace detail {

template<class T>
struct ds
{
    void dsm();
};

template<>
struct ds<Node>
{
    void dn();
};

} // namespace detail

template<class T>
using dsa = detail::ds<T>;

template<class... Ts>
struct tup
{
    void tprim();
};

template<>
struct tup<int>
{
    void one();
};

template<class... Ts>
using tup_alias = tup<Ts...>;

template<class T, int N>
struct arr
{
    void aprim();
};

template<>
struct arr<int, 3>
{
    void three();
};

template<int N>
using arr3 = arr<int, N>;

template<class T>
struct wr
{
    void wprim();
};

template<>
struct wr<sn<Node>>
{
    void wspec();
};

template<class T>
using wra = wr<T>;

template<class T>
struct tr
{
    void tprim();
};

template<class T>
struct tr<sn<T>>
{
    void tspec();
};

template<class T>
using tra = tr<T>;

template<class T>
struct pw
{
    void pprim();
};

template<>
struct pw<Node>
{
    void pspec();
};

namespace other {

template<class T>
struct os
{
    void oprim();
};

template<>
struct os<Node>
{
    void oa();
};

struct oplain
{
    void op();
};

template<class T>
struct os2
{
    void o2prim();
};

template<>
struct os2<Node>
{
    void o2a();
};

struct o
{
    void m();
};

enum class SE { s1, s2 };

} // namespace other

namespace net = other;
using other::os2;
using other::oplain;

namespace na = other;
namespace nb = na;
namespace nc = nb;
using nb::o;
using other::SE;

struct Basis
{
    void g();
    void g(int);

    struct Nested
    {
        void nm();
    };
};

struct D : Basis
{
    using Basis::g;
    void g(double);
    using Basis::Nested;
};

struct P : private Basis
{
    using Basis::g;
    using Basis::Nested;
};

struct cursor
{
    void move(int);

    struct mark
    {
        void set();
    };
};

enum class level { low, high };

template<class T, unsigned long N>
struct parr
{
    void prim();
};

template<class T, unsigned long N>
struct parr<T*, N>
{
    void ptr();
};

template<class T>
struct psize
{
    void prim();
};

template<class T, unsigned long N>
struct psize<parr<T, N>>
{
    void ofarr();
};

struct phasty
{
    using type = int;
};

template<class T, int V>
struct pty
{
    void prim();
};

template<class T, typename T::type V>
struct pty<T*, V>
{
    void ptr();
};

class QObject
{
public:
    void connect();

    struct Meta
    {
        int x();
    };

    friend bool operator==(QObject const&, QObject const&);
    friend void swap(QObject&, QObject&);
};

class QPaintDevice
{
public:
    int depth();
};

class QWidget : public QObject, public QPaintDevice
{
public:
    void show();

    struct Geometry
    {
        int width();
    };
};

class QDialog : public QWidget
{
public:
    int exec();
};

class QFrame : public QObject
{
public:
    void frame();
};

inline namespace v2 {

struct shared
{
    void lib_only();
};

} // namespace v2

enum class hue { warm, cool };

class dwidget
{
public:
    void draw();
};

template<class T>
struct nest
{
    void prim();
};

template<>
struct nest<nest<char>>
{
    void bb();
};

namespace sockets {

class acceptor
{
public:
    void accept();

    struct options
    {
        bool reuse();
    };
};

} // namespace sockets

class pane
{
public:
    void show_pane();

    struct kind
    {
        void k();
    };
};

namespace fwdonly {

class holder
{
public:
    void hold();
};

} // namespace fwdonly

class Gadget4
{
public:
    void g();

    struct Inner
    {
        int x;
    };
};

class Ov
{
public:
    void f(int);
    void f(double);
};

} // namespace lib

namespace libns {

struct thing
{
    void m();
};

} // namespace libns

class gwidget
{
public:
    void show();
};
