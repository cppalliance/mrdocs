#include "lib.hpp"

namespace lib2 {

struct derived : lib::QWidget
{
    void own();
};

template<class T>
using tbox = lib::wr<T>;

} // namespace lib2
