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

#ifndef MRDOCS_API_ENGINES_LUA_TABLE_HPP
#define MRDOCS_API_ENGINES_LUA_TABLE_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Engines/Lua/Scope.hpp>
#include <mrdocs/Engines/Lua/Value.hpp>

namespace mrdocs {
namespace lua {

/** A Lua table.
*/
class MRDOCS_DECL Table : public Value
{
    friend struct Access;

public:
    /** Construct a table by copying fields from a DOM object.
    */
    Table(Scope& scope, dom::Object const& obj);
    /** Wrap an existing Lua value as a table.
    */
    Table(Value value);
    /** Create an empty table in the given scope.
    */
    explicit Table(Scope& scope);

    //MRDOCS_DECL Value get(ZString key) const;

    /** Retrieve a table entry by key; returns nil if missing.
        @param key Table key to look up.
        @return Value stored at key or nil if absent.
    */
    Value
    get(
        std::string_view key) const;

    /** Create or replace the value with a key.

        @param key The key to set.
        @param value The value to set.
    */
    void
    set(
        std::string_view key,
        Param value) const;

private:
    Expected<Value>
    callImpl(
        std::string_view name,
        Param const* data,
        std::size_t size) const;

    Table(int index, Scope&);
};

} // lua
} // mrdocs

#endif // MRDOCS_API_ENGINES_LUA_TABLE_HPP
