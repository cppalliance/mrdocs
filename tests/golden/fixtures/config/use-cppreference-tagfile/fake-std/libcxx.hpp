// A stand-in for libc++, which declares its names in the inline namespace
// `std::__1`. The fixture excludes it the way a project excludes the headers
// of its dependencies.
namespace std {
inline namespace __1 {

template<class T>
class vector
{
public:
    void push_back(T const& value);
};

} // __1
} // std
