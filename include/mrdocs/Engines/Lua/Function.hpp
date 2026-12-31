//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_ENGINES_LUA_FUNCTION_HPP
#define MRDOCS_API_ENGINES_LUA_FUNCTION_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Engines/Lua/Value.hpp>

namespace mrdocs {
namespace lua {

/** A Lua function.
*/
class MRDOCS_DECL
    Function : public Value
{
    friend struct Access;

public:
    /** Construct a function wrapper from an existing value.
    */
    Function(Value value);

private:
    Function(int index, Scope&) noexcept;
};

} // lua
} // mrdocs

#endif // MRDOCS_API_ENGINES_LUA_FUNCTION_HPP
