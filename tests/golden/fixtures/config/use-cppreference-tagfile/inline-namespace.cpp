#include "fake-std/libcxx.hpp"

namespace app {

/** Names in an inline namespace of the standard library link to cppreference.com.

    A @ref std::vector and a member, @ref std::vector::push_back, link as
    if `vector` were declared directly in `std`, as is the return type.
*/
std::vector<int>
ids();

} // app
