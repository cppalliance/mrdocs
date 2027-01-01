// A stand-in for the standard library, which the fixture excludes the way a
// project excludes the headers of its dependencies.
namespace std {

template<class C>
class basic_string
{
public:
    unsigned long size() const;
};

using string = basic_string<char>;

template<class C>
class basic_string_view
{
public:
    C const* data() const;
};

using string_view = basic_string_view<char>;

} // std
