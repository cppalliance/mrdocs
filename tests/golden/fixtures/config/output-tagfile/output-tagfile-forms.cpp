// NOTE: This golden test writes a tagfile for a header that holds one symbol of
// each form a reference can take, so that the tagfile shows what MrDocs writes
// for them. The round-trip fixture config/input-tagfiles/doxygen-forms/forms-mrdocs
// reads the tagfile back.

namespace lib {

struct base
{
    int inherited;
};

template<class T>
struct box
{
    T get();
};

template<>
struct box<int>
{
    int get_int();
};

template<class T>
struct box<T*>
{
    T* get_ptr();
};

template<class T>
using box_alias = box<T>;

class widget : public base
{
public:
    widget();
    widget(int);
    ~widget();

    void h();
    void h() const;
    void h() volatile;

    void r() &;
    void r() &&;

    void n() noexcept;

    bool operator==(widget const&) const;
    int operator()() const;
    widget& operator+=(double);
    widget& operator+=(widget const&);
    explicit operator bool() const;
    operator int() const;

    template<class T>
    void mt();

    struct nested
    {
        void deep();
    };

    enum class color { red, green };
    enum plain { one, two };

    int data;
    using value_type = int;
};

using widget_alias = widget;
typedef widget widget_td;

void f();
void f(int);
void f(double);
void f(int, char const*);

template<class T>
void g(T);

template<>
void g<int>(int);

int var;

namespace detail {

struct helper
{
    void assist();
};

} // namespace detail

inline namespace v2 {

struct gadget
{
    void run();
};

struct tag_a
{
};

struct tag_b
{
};

template<class T, class C = char>
struct fm
{
    void prim();
};

template<>
struct fm<tag_a>
{
    void fa();
};

template<>
struct fm<tag_b>
{
    void fb();
};

} // namespace v2

} // namespace lib

namespace lib {

template<class T>
concept always = true;

} // namespace lib

namespace lib {

// Template parameters declared with a type-constraint are written as declared
template<class T>
struct constrained
{
    void primary();
};

template<always T>
struct constrained<T*>
{
    void pointer();
};

template<always auto N, always... Ts>
struct constrained_pack
{
};

// A non-type parameter whose type is a member of another parameter is written
// with typename, as Doxygen writes it
struct member_type
{
    using type = int;
};

template<class T, int V>
struct dependent_value
{
    void primary();
};

template<class T, typename T::type V>
struct dependent_value<T*, V>
{
    void pointer();
};

} // namespace lib
