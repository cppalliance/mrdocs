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

#include "../Support/Proxy.hpp"
#include "LuaHandlebars.hpp"
#include <mrdocs/Engines/Lua.hpp>
#include <mrdocs/Handlebars.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <llvm/Support/raw_ostream.h>
#include <format>
#include <mutex>
#include <optional>
#include <print>

// Lua's upstream headers are C-only and ship without `extern "C"` guards.
// Wrap the includes here.
extern "C" {
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
}

namespace mrdocs {
namespace lua {

#define LUA_INVALID_INDEX 0

// light userdata key for storing Context::Impl
static char gImplKey{};

//------------------------------------------------
//
// API
//
//------------------------------------------------

static void domObject_push_metatable(Access& A);
static void domArray_push(Access& A, dom::Array const&);
static void domValue_push(Access& A, dom::Value const&);

// Convert a Lua value at the given stack index into a `dom::Value`.
// Used by `__newindex` so scripts can write structured values
// (tables become objects or arrays based on key shape), and by `__call`
// for the arguments a script passes to a DOM function.
static dom::Value luaValueToDom(lua_State* L, int index);

// Convert a userdata or a function at an absolute stack index into a
// `dom::Value`: the object or array a DOM userdata holds, or a function
// that calls the Lua function. Defined once `Access` is.
static dom::Value luaHandleToDom(lua_State* L, int absIdx);

static dom::Value
luaTableToDom(lua_State* L, int absIdx)
{
    // A table with any string key becomes a `dom::Object`; otherwise
    // it is treated as a 1-based array, matching the convention Lua
    // scripts already use.
    bool hasStringKey = false;
    lua_pushnil(L);
    while (lua_next(L, absIdx) != 0)
    {
        if (lua_type(L, -2) == LUA_TSTRING)
        {
            hasStringKey = true;
            lua_pop(L, 2);
            break;
        }
        lua_pop(L, 1);
    }

    if (hasStringKey)
    {
        dom::Object obj;
        lua_pushnil(L);
        while (lua_next(L, absIdx) != 0)
        {
            if (lua_type(L, -2) == LUA_TSTRING)
            {
                std::size_t klen = 0;
                char const* kdata = lua_tolstring(L, -2, &klen);
                obj.set(
                    std::string_view(kdata, klen),
                    luaValueToDom(L, -1));
            }
            lua_pop(L, 1);
        }
        return dom::Value(std::move(obj));
    }

    dom::Array arr;
    lua_Unsigned const len = lua_rawlen(L, absIdx);
    for (lua_Unsigned i = 1; i <= len; ++i)
    {
        lua_rawgeti(L, absIdx, static_cast<lua_Integer>(i));
        arr.push_back(luaValueToDom(L, -1));
        lua_pop(L, 1);
    }
    return dom::Value(std::move(arr));
}

static dom::Value
luaValueToDom(lua_State* L, int index)
{
    int const absIdx = lua_absindex(L, index);
    switch (lua_type(L, absIdx))
    {
    case LUA_TNIL:
        return dom::Value(nullptr);
    case LUA_TBOOLEAN:
        return dom::Value(lua_toboolean(L, absIdx) != 0);
    case LUA_TNUMBER:
        if (lua_isinteger(L, absIdx))
        {
            return dom::Value(
                static_cast<std::int64_t>(lua_tointeger(L, absIdx)));
        }
        return dom::Value(
            static_cast<std::int64_t>(lua_tonumber(L, absIdx)));
    case LUA_TSTRING:
    {
        std::size_t len = 0;
        char const* data = lua_tolstring(L, absIdx, &len);
        return dom::Value(std::string(data, len));
    }
    case LUA_TTABLE:
        return luaTableToDom(L, absIdx);
    case LUA_TUSERDATA:
    case LUA_TFUNCTION:
        return luaHandleToDom(L, absIdx);
    default:
        return dom::Value();
    }
}

//------------------------------------------------
//
// Context, Scope
//
//------------------------------------------------

struct Context::Impl
    : std::enable_shared_from_this<Context::Impl>
{
    lua_State* L = nullptr;

    // Serialize access to the state, which a `Scope` and the call of a Lua
    // function from C++ use. A read of a DOM value makes a userdata and can run
    // the garbage collector, so it changes the state too
    std::recursive_mutex mtx;

    int objMetaRef = LUA_NOREF;
    int arrMetaRef = LUA_NOREF;
    int funcMetaRef = LUA_NOREF;

    // The table with the userdata of each DOM object, array and function that
    // a script can still reach (see `pushUserdataOf`)
    int userdataRef = LUA_NOREF;

    ~Impl();
    Impl();
};

Context::
Impl::
~Impl()
{
    lua_close(L);
}

Context::
Impl::
Impl()
    : L(luaL_newstate())
{
    luaL_openlibs(L);

    // Store `this` at G[&gImplKey]
    lua_pushglobaltable(L);
    lua_pushlightuserdata(L, &gImplKey);
    lua_pushlightuserdata(L, this);
    lua_settable(L, -3);
    lua_pop(L, 1);
}



//------------------------------------------------
//
// Access
//
//------------------------------------------------

struct Access
{
    // The state of a context, named here because only `Access` may name
    // it, for the code of this file that keeps a state weakly
    using Impl = Context::Impl;

    lua_State* L_ = nullptr;
    Context::Impl* impl_ = nullptr;

    explicit
    Access(lua_State* L)
        : L_(L)
    {
    }

    explicit
    Access(Context const& ctx) noexcept
        : L_(ctx.impl_->L)
        , impl_(ctx.impl_.get())
    {
    }

    explicit
    Access(Scope& scope) noexcept
        : L_(scope.ctx_.impl_->L)
        , impl_(scope.ctx_.impl_.get())
    {
    }

    operator lua_State*() const noexcept
    {
        return L_;
    }

    Context::Impl*
    operator->() noexcept
    {
        if(! impl_)
        {
            // Recover Impl* from registry
            lua_pushglobaltable(L_);
            lua_pushlightuserdata(L_, &gImplKey);
            lua_rawget(L_, -2);
            impl_ = static_cast<Context::Impl*>(
                lua_touserdata(L_, -1));
            lua_pop(L_, 2);
        }
        return impl_;
    }

    //--------------------------------------------

    static int index(Value const& v) noexcept
    {
        return v.index_;
    }

    static void addref(Scope& scope) noexcept
    {
        ++scope.refs_;
    }

    static void release(Scope& scope) noexcept
    {
        if(--scope.refs_ > 0)
            return;
        scope.reset();
    }

    static void swap(Value& v0, Value& v1) noexcept
    {
        std::swap(v0.scope_, v1.scope_);
        std::swap(v0.index_, v1.index_);
    }

    static void push(
        Param const& param, Scope& scope)
    {
        param.push(scope);
    }

    template<class T, class... Args>
    static T construct(Args&&... args)
    {
        return T(std::forward<Args>(args)...);
    }
};

//------------------------------------------------
//
// Lua helpers
//
//------------------------------------------------

static
void
luaM_report(
    Error const& err,
    [[maybe_unused]] source_location loc =
        source_location::current())
{
    SourceLocation Loc(err.location());
    std::print("{}\n"
               //"    at {}({})\n",
               ,
               err.message(), Loc.file_name()
               //,Loc.line()
    );
}

// Pop the Lua error off the stack
// and return it as an Error object.
static
Error
luaM_popError(
    lua_State* L,
    source_location loc =
        source_location::current())
{
    std::size_t len;
    auto const data = lua_tolstring(L, -1, &len);
    Error err(std::string(data, len), loc);
    lua_pop(L, 1);
    return err;
}

// Return a string_view representing
// the string at the given stack index.
static
std::string_view
luaM_getstring(
    lua_State* L, int index)
{
    std::size_t size;
    auto data = lua_tolstring(L, index, &size);
    return { data, size };
}

// Shortcut to push a string_view as a string
static
void
luaM_pushstring(
    lua_State* L, std::string_view s)
{
    lua_pushlstring(L, s.data(), s.size());
}

//------------------------------------------------
//
// One userdata for each DOM value
//
//------------------------------------------------

// Push the table with the userdata of the DOM values, by the hash of the
// identity of the value. A script then gets the same userdata each time, so
// `symbol.doc == symbol.doc`, and it can be the key of a table.
//
// The values of the table are weak, so Lua removes an entry when no script
// holds the userdata.
static
void
pushUserdataTable(Access& A)
{
    if (A->userdataRef != LUA_NOREF)
    {
        lua_rawgeti(A, LUA_REGISTRYINDEX, A->userdataRef);
        return;
    }
    lua_createtable(A, 0, 0);
    lua_createtable(A, 0, 1);
    luaM_pushstring(A, "v");
    lua_setfield(A, -2, "__mode");
    lua_setmetatable(A, -2);
    lua_pushvalue(A, -1);
    A->userdataRef = luaL_ref(A, LUA_REGISTRYINDEX);
}

// What the userdata of a DOM object, array or function holds
template <class T>
struct HeldValue
{
    T value;

    // The identity of the value when the userdata was made
    ValueIdentity identity;
};

// Return what the userdata of a DOM value of type `T` holds
template <class T>
static
HeldValue<T>&
heldValue(Access& A, int index)
{
    MRDOCS_ASSERT(lua_type(A, index) == LUA_TUSERDATA);
    return *static_cast<HeldValue<T>*>(lua_touserdata(A, index));
}

// Return the key of a DOM value in the table of the userdata
static
lua_Integer
userdataKey(ValueIdentity const& identity)
{
    return static_cast<lua_Integer>(std::hash<ValueIdentity>()(identity));
}

// Push the userdata of a DOM value of type `T`. Return false, and push nothing,
// when no script holds one.
//
// The entry can be the one of another DOM value. Two identities can have the
// same hash, and the proxy of an element has another target once its vector
// moved, so the identities are compared.
template <class T>
static
bool
pushUserdataOf(Access& A, ValueIdentity const& identity)
{
    pushUserdataTable(A);
    if (lua_rawgeti(A, -1, userdataKey(identity)) == LUA_TNIL ||
        heldValue<T>(A, -1).identity != identity ||
        valueIdentityOf(heldValue<T>(A, -1).value) != identity)
    {
        lua_pop(A, 2);
        return false;
    }
    lua_remove(A, -2);
    return true;
}

// Remove the entry of a userdata that Lua is finalizing.
//
// A collection removes the entry before it calls `__gc`, and a script can have
// another userdata of the same DOM value by then. `lua_close` calls every
// `__gc` with the entries in place, and a `__gc` of the script that runs later
// must not find a destroyed userdata.
static
void
dropUserdataOf(Access& A, int index, ValueIdentity const& identity)
{
    index = lua_absindex(A, index);
    pushUserdataTable(A);
    lua_rawgeti(A, -1, userdataKey(identity));
    if (lua_rawequal(A, -1, index))
    {
        lua_pushnil(A);
        lua_rawseti(A, -3, userdataKey(identity));
    }
    lua_pop(A, 2);
}

// Push the userdata of a DOM value, which is the one a script holds or a new
// one with the metatable that `pushMetatable` pushes
template <class T>
static
void
pushUserdata(Access& A, T value, void (*pushMetatable)(Access&))
{
    ValueIdentity const identity = valueIdentityOf(value);
    MRDOCS_CHECK_OR(!pushUserdataOf<T>(A, identity));
    void* const memory = lua_newuserdatauv(A, sizeof(HeldValue<T>), 0);
    pushMetatable(A);
    lua_setmetatable(A, -2);
    std::construct_at(
        static_cast<HeldValue<T>*>(memory), std::move(value), identity);
    pushUserdataTable(A);
    lua_pushvalue(A, -2);
    lua_rawseti(A, -2, userdataKey(identity));
    lua_pop(A, 1);
}

// Destroy what a userdata holds, in its `__gc`
template <class T>
static
void
destroyUserdata(Access& A, int index)
{
    HeldValue<T>& held = heldValue<T>(A, index);
    dropUserdataOf(A, index, held.identity);
    std::destroy_at(&held);
}

// Return the callback for Lua that runs `F`, a lambda with no captures.
//
// A DOM value can throw: a write to a read-only object does, and so does a
// read of a `ctx.corpus` that is no longer valid. Lua is written in C, so the
// exception becomes an error of the script here. The error is raised after the
// `catch`, since `lua_error` does not return and would leak the exception.
template <class F>
static
lua_CFunction
withScriptErrors(F)
{
    return [](lua_State* L) -> int
    {
        try
        {
            return F{}(L);
        }
        catch (std::exception const& ex)
        {
            luaL_where(L, 1);
            lua_pushstring(L, ex.what());
            lua_concat(L, 2);
        }
        return lua_error(L);
    };
}

//------------------------------------------------
//
// dom::Array
//
//------------------------------------------------

// Return a userdata as a dom::ArrayPtr&
static
dom::Array&
domArray_get(
    Access& A, int index)
{
    return heldValue<dom::Array>(A, index).value;
}

// Push the domArray metatable onto the stack
static
void
domArray_push_metatable(
    Access& A)
{
    if(A->arrMetaRef != LUA_NOREF)
    {
        lua_rawgeti(A, LUA_REGISTRYINDEX, A->arrMetaRef);
        return;
    }

    lua_createtable(A, 0, 4);

    // Effect:      return t[i]
    // Signature:   (t, i)
    //
    // Lua-convention 1-indexed: `arr[1]` is the first element, and any
    // index outside `[1, #arr]` returns nil. Together with `__len` and
    // a 1-indexed `__pairs`, this is what makes the standard `ipairs`,
    // `pairs`, and `#` operator work.
    luaM_pushstring(A, "__index");
    lua_pushcfunction(A, withScriptErrors(
    [](lua_State* L)
    {
        Access A(L);
        if(! lua_isnumber(A, 2))
        {
            // `equals` of a proxy is the only key that is no number
            dom::Value function;
            if (auto const* const proxy = dynamic_cast<Proxy const*>(
                    domArray_get(A, 1).impl().get());
                proxy && lua_type(A, 2) == LUA_TSTRING)
            {
                function = proxy->function(luaM_getstring(A, 2));
            }
            domValue_push(A, function);
            return 1;
        }
        lua_Number raw = lua_tonumber(A, 2);
        auto const& arr = domArray_get(A, 1);
        lua_pop(A, lua_gettop(A));
        if(raw >= 1 &&
           static_cast<std::size_t>(raw) <= arr.size())
        {
            domValue_push(
                A,
                arr.at(static_cast<std::size_t>(raw) - 1));
        }
        else
        {
            lua_pushnil(A);
        }
        return 1;
    }));
    lua_settable(A, -3);

    // Effect:      return #t
    // Signature:   (t)
    luaM_pushstring(A, "__len");
    lua_pushcfunction(A, withScriptErrors(
    [](lua_State* L)
    {
        Access A(L);
        auto const& arr = domArray_get(A, 1);
        lua_pushinteger(A, static_cast<lua_Integer>(arr.size()));
        return 1;
    }));
    lua_settable(A, -3);

    // Effect:      return next(t [, index])
    // Signature:   (t [, index])
    //
    // The upvalue holds the next 1-indexed key to yield.
    static constexpr auto const next =
    [](lua_State* L)
    {
        Access A(L);
        auto const narg = lua_gettop(A);
        auto arr = domArray_get(A, 1);
        lua_pop(A, narg);
        if( arr.empty() ||
            lua_isnil(A, lua_upvalueindex(1)))
        {
            lua_pushnil(A);
            lua_pushnil(A);
            return 2;
        }
        lua_Number key = lua_tonumber(A, lua_upvalueindex(1));
        lua_pushnumber(A, key);
        domValue_push(
            A,
            arr.at(static_cast<std::size_t>(key) - 1));
        ++key;
        if(static_cast<std::size_t>(key) <= arr.size())
            lua_pushnumber(A, key);
        else
            lua_pushnil(A);
        lua_replace(A, lua_upvalueindex(1));
        return 2;
    };

    // Effect:      return pairs(t)
    // Signature:   (t)
    //
    // First key handed to `next` is 1 (Lua convention).
    luaM_pushstring(A, "__pairs");
    lua_pushcfunction(A, withScriptErrors(
    [](lua_State* L)
    {
        Access A(L);
        auto arr = domArray_get(A, 1);
        if(! arr.empty())
            lua_pushnumber(A, 1);
        else
            lua_pushnil(A);
        lua_pushcclosure(A, withScriptErrors(next), 1);
        lua_rotate(A, -2, 1);
        lua_pushnil(A);
        return 3;
    }));
    lua_settable(A, -3);

    // Effect:      ~SharedPtr<dom::Array>
    // Signature:   (table)
    luaM_pushstring(A, "__gc");
    lua_pushcfunction(A,
    [](lua_State* L)
    {
        Access A(L);
        destroyUserdata<dom::Array>(A, 1);
        return 0;
    });
    lua_settable(A, -3);

    lua_pushvalue(A, -1);
    A->arrMetaRef = luaL_ref(A, LUA_REGISTRYINDEX);
}

// Push a dom::Array onto the stack
static
void
domArray_push(
    Access& A,
    dom::Array const& arr)
{
    pushUserdata(A, arr, domArray_push_metatable);
}

//------------------------------------------------
//
// dom::Object
//
//------------------------------------------------

// Return a userdata as a dom::ObjectPtr&
static
dom::Object&
domObject_get(
    Access& A, int index)
{
    return heldValue<dom::Object>(A, index).value;
}

static
void
domObject_push(
    Access& A,
    dom::Object const& obj);

// Call a function of an object with no arguments. On failure it pushes the
// message of the error and returns false.
static
bool
callMember(
    Access& A,
    dom::Object const& calledObject,
    std::string_view const name,
    dom::Value& returnValue)
{
    try
    {
        dom::Expected<dom::Value> called =
            calledObject.get(name).getFunction().call(dom::Array());
        if (called)
        {
            returnValue = std::move(*called);
            return true;
        }
        luaM_pushstring(A, called.error().message());
    }
    catch (std::exception const& ex)
    {
        luaM_pushstring(A, ex.what());
    }
    return false;
}

// The step of a `for` loop over a JavaScript iterator. The upvalues are the
// iterator and the number of values it gave. It returns the next number and
// value, or nil at the end.
static
int
nextOfIterator(lua_State* L)
{
    Access A(L);
    bool failed = false;
    bool done = false;
    {
        dom::Value step;
        failed = !callMember(
            A, domObject_get(A, lua_upvalueindex(1)), "next", step);
        if (!failed && !step.isObject())
        {
            failed = true;
            luaM_pushstring(A, "the `next` function returned no object");
        }
        done = failed || step.get("done").isTruthy();
        if (!done)
        {
            lua_Integer const count =
                lua_tointeger(A, lua_upvalueindex(2)) + 1;
            lua_pushinteger(A, count);
            lua_pushvalue(A, -1);
            lua_replace(A, lua_upvalueindex(2));
            domValue_push(A, step.get("value"));
        }
    }
    if (failed)
    {
        return lua_error(L);
    }
    if (done)
    {
        lua_pushnil(A);
        return 1;
    }
    return 2;
}

// Push the domObject metatable onto the stack
static
void
domObject_push_metatable(
    Access& A)
{
    if(A->objMetaRef != LUA_NOREF)
    {
        lua_rawgeti(A, LUA_REGISTRYINDEX, A->objMetaRef);
        return;
    }

    lua_createtable(A, 0, 4);

    // Effect:      return t[k]
    // Signature:   (t, k)
    luaM_pushstring(A, "__index");
    lua_pushcfunction(A, withScriptErrors(
    [](lua_State* L)
    {
        Access A(L);
        domValue_push(A,
            domObject_get(A, 1).get(
                luaM_getstring(A, 2)));
        return 1;
    }));
    lua_settable(A, -3);

    // Effect:      t[k] = v
    // Signature:   (t, k, v)
    //
    // Routes the assignment through `dom::Object::set` on the
    // underlying holder. The default `dom::Object` writes to its own
    // overlay; the symbol-proxy implementation used by corpus
    // extensions overrides `set` to mutate the live C++ object
    // instead.
    luaM_pushstring(A, "__newindex");
    lua_pushcfunction(A, withScriptErrors(
    [](lua_State* L)
    {
        Access A(L);
        auto& obj = domObject_get(A, 1);
        auto key = luaM_getstring(A, 2);
        dom::Value value = luaValueToDom(L, 3);
        obj.set(key, std::move(value));
        return 0;
    }));
    lua_settable(A, -3);

    // Effect:      return pairs(t)
    // Signature:   (t)
    //
    // An object with a `values` function iterates the values of the
    // iterator that function returns, the way a JavaScript `Set` does:
    // `pairs(ctx.corpus)` gives a count from 1 and the object of each
    // symbol. The iterator itself can be given to `pairs` too. Any other
    // object iterates its keys and values.
    luaM_pushstring(A, "__pairs");
    lua_pushcfunction(A, withScriptErrors(
    [](lua_State* L)
    {
        Access A(L);
        auto& obj = domObject_get(A, 1);
        bool hasNext = false;
        // An error is raised once the C++ objects are gone
        bool failed = false;
        {
            dom::Value iterator = obj;
            if (obj.get("values").isFunction())
            {
                failed = !callMember(A, obj, "values", iterator);
            }
            hasNext = !failed && iterator.isObject() &&
                iterator.getObject().get("next").isFunction();
            if (hasNext)
            {
                domObject_push(A, iterator.getObject());
            }
        }
        if (failed)
        {
            return lua_error(L);
        }
        if (hasNext)
        {
            lua_pushinteger(A, 0);
            lua_pushcclosure(A, withScriptErrors(
                [](lua_State* L) { return nextOfIterator(L); }), 2);
            return 1;
        }
        if(! obj.empty())
            lua_pushnumber(A, 0);
        else
            lua_pushnil(A);
        // Effect:      return next(t [, index])
        // Signature:   (t [, index])
        lua_pushcclosure(A, withScriptErrors(
        [](lua_State* L)
        {
            Access A(L);
            auto const narg = lua_gettop(A);
            auto& obj = domObject_get(A, 1);
            lua_pop(A, narg);
            if( obj.empty() ||
                lua_isnil(A, lua_upvalueindex(1)))
            {
                lua_pushnil(A);
                lua_pushnil(A);
                return 2;
            }
            auto index = lua_tonumber(A, lua_upvalueindex(1));
            // Visit obj and get the index-th element and key
            std::size_t i = 0;
            obj.visit([&](dom::String key, dom::Value value)
            {
                if (i == index) {
                    luaM_pushstring(A, key);
                    domValue_push(A, value);
                    return false;
                }
                ++i;
                return true;
            });
            ++index;
            if(index < obj.size())
                lua_pushnumber(A, index);
            else
                lua_pushnil(A);
            lua_replace(A, lua_upvalueindex(1));
            return 2;
        }), 1);
        lua_rotate(A, -2, 1);
        lua_pushnil(A);
        return 3;
    }));
    lua_settable(A, -3);

    // Effect:      ~SharedPtr<dom::Object>
    // Signature:   (table)
    luaM_pushstring(A, "__gc");
    lua_pushcfunction(A,
    [](lua_State* L)
    {
        Access A(L);
        destroyUserdata<dom::Object>(A, 1);
        return 0;
    });
    lua_settable(A, -3);

    lua_pushvalue(A, -1);
    A->objMetaRef = luaL_ref(A, LUA_REGISTRYINDEX);
}

// Push a dom::Object onto the stack
static
void
domObject_push(
    Access& A,
    dom::Object const& obj)
{
    pushUserdata(A, obj, domObject_push_metatable);
}

//------------------------------------------------
//
// dom::Function
//
//------------------------------------------------

static
dom::Function&
domFunction_get(Access& A, int index)
{
    return heldValue<dom::Function>(A, index).value;
}

// Push the domFunction metatable onto the stack
static
void
domFunction_push_metatable(
    Access& A)
{
    if(A->funcMetaRef != LUA_NOREF)
    {
        lua_rawgeti(A, LUA_REGISTRYINDEX, A->funcMetaRef);
        return;
    }

    lua_createtable(A, 0, 2);

    // Effect:      collect Lua args, dispatch to dom::Function::call,
    //              push the resulting dom::Value.
    // Signature:   (userdata, args...)
    //
    // The userdata at index 1 is the function holder. The call args start at
    // index 2, or at 3 in a call with a colon, as `corpus:lookup("f")`. Errors from `call` are turned into Lua errors
    // so a script can recover with `pcall`.
    luaM_pushstring(A, "__call");
    lua_pushcfunction(A, withScriptErrors(
    [](lua_State* L)
    {
        Access A(L);
        int const top = lua_gettop(A);
        // Keep every C++ object (args, fn, result, and any Error the result
        // holds) inside this scope so all of them are destroyed before a
        // failure raises a Lua error. lua_error never returns: it longjmps,
        // skipping C++ destructors, so an object alive across it leaks. On
        // failure the message is copied onto the Lua stack first; the error
        // is raised only after the scope exits and the C++ objects are gone.
        {
            dom::Function fn = domFunction_get(A, 1);
            // `a:equals(b)` is `a.equals(a, b)`, so leave out the `a`
            ProxyTarget self = valueIdentityOf(fn).target;
            bool const isMember = std::exchange(self.member, nullptr);
            bool const hasSelf = isMember && self.address && top > 2 &&
                proxyTargetOf(luaValueToDom(L, 2)) == self;
            dom::Array args;
            for (int i = hasSelf ? 3 : 2; i <= top; ++i)
            {
                args.push_back(luaValueToDom(L, i));
            }
            Expected<dom::Value> result = fn.call(args);
            if (result)
            {
                domValue_push(A, *result);
                return 1;
            }
            lua_pushstring(L, result.error().reason().c_str());
        }
        return lua_error(L);
    }));
    lua_settable(A, -3);

    // Effect:      ~dom::Function
    // Signature:   (userdata)
    luaM_pushstring(A, "__gc");
    lua_pushcfunction(A,
    [](lua_State* L)
    {
        Access A(L);
        destroyUserdata<dom::Function>(A, 1);
        return 0;
    });
    lua_settable(A, -3);

    lua_pushvalue(A, -1);
    A->funcMetaRef = luaL_ref(A, LUA_REGISTRYINDEX);
}

// Push a dom::Function onto the stack
static
void
domFunction_push(
    Access& A,
    dom::Function fn)
{
    pushUserdata(A, std::move(fn), domFunction_push_metatable);
}

//------------------------------------------------
//
// dom::Value
//
//------------------------------------------------

static void
domValue_push(
    Access& A,
    dom::Value const& value)
{
    switch(value.kind())
    {
    case dom::Kind::Null:
        return lua_pushnil(A);
    case dom::Kind::Undefined:
        // Lua has a single nullary value, so an absent field (for example
        // the global namespace's name) maps to nil just as Null does.
        return lua_pushnil(A);
    case dom::Kind::Boolean:
        return lua_pushboolean(A, value.getBool());
    case dom::Kind::Integer:
        return lua_pushnumber(A, value.getInteger());
    case dom::Kind::String:
    case dom::Kind::SafeString:
        // A SafeString is already marked safe for an output format; to a
        // Lua script it is just its bytes.
        return luaM_pushstring(A, value.getString());
    case dom::Kind::Array:
        return domArray_push(A, value.getArray());
    case dom::Kind::Object:
        return domObject_push(A, value.getObject());
    case dom::Kind::Function:
        return domFunction_push(A, value.getFunction());
    default:
        MRDOCS_UNREACHABLE();
    }
}

//------------------------------------------------

// The registry reference of a Lua function a script passed to a DOM
// function, such as the callback of `corpus.forEach`. It holds the state
// weakly, so a function kept in the state does not keep the state alive,
// and drops the reference when the last copy of the function goes.
struct LuaFunctionRef
{
    std::weak_ptr<Access::Impl> impl;
    int ref = LUA_NOREF;

    LuaFunctionRef(std::weak_ptr<Access::Impl> i, int r) noexcept
        : impl(std::move(i))
        , ref(r)
    {
    }

    LuaFunctionRef(LuaFunctionRef const&) = delete;
    LuaFunctionRef& operator=(LuaFunctionRef const&) = delete;

    ~LuaFunctionRef()
    {
        if (std::shared_ptr<Access::Impl> const state = impl.lock())
        {
            std::lock_guard<std::recursive_mutex> const lock(state->mtx);
            luaL_unref(state->L, LUA_REGISTRYINDEX, ref);
        }
    }
};

static
dom::Value
luaHandleToDom(lua_State* L, int absIdx)
{
    Access A(L);
    if (lua_type(L, absIdx) == LUA_TFUNCTION)
    {
        lua_pushvalue(L, absIdx);
        auto const handle = std::make_shared<LuaFunctionRef>(
            A->weak_from_this(), luaL_ref(L, LUA_REGISTRYINDEX));
        return dom::Value(dom::makeVariadicInvocable(
            [handle](dom::Array const& args) -> dom::Expected<dom::Value>
            {
                std::shared_ptr<Access::Impl> const state =
                    handle->impl.lock();
                if (!state)
                {
                    return Unexpected(dom::Error(
                        "the Lua state of the function is gone"));
                }
                std::lock_guard<std::recursive_mutex> const lock(state->mtx);
                lua_State* const S = state->L;
                int const top = lua_gettop(S);
                Access B(S);
                lua_rawgeti(S, LUA_REGISTRYINDEX, handle->ref);
                for (std::size_t i = 0; i < args.size(); ++i)
                {
                    domValue_push(B, args.get(i));
                }
                if (lua_pcall(S, static_cast<int>(args.size()), 1, 0) != LUA_OK)
                {
                    std::size_t len = 0;
                    char const* const text = lua_tolstring(S, -1, &len);
                    std::string message = text
                        ? std::string(text, len)
                        : std::string("error in a Lua function");
                    lua_settop(S, top);
                    return Unexpected(dom::Error(std::move(message)));
                }
                dom::Value result = luaValueToDom(S, -1);
                lua_settop(S, top);
                return result;
            }));
    }
    if (!lua_getmetatable(L, absIdx))
    {
        return dom::Value();
    }
    dom::Value result;
    if (A->objMetaRef != LUA_NOREF)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, A->objMetaRef);
        if (lua_rawequal(L, -2, -1))
        {
            result = dom::Value(domObject_get(A, absIdx));
        }
        lua_pop(L, 1);
    }
    if (result.isUndefined() && A->arrMetaRef != LUA_NOREF)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, A->arrMetaRef);
        if (lua_rawequal(L, -2, -1))
        {
            result = dom::Value(domArray_get(A, absIdx));
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return result;
}

//------------------------------------------------

static
char const*
Reader(
    lua_State *,
    void* data,
    size_t* size)
{
    std::string_view& s = *static_cast<
        std::string_view*>(data);
    if(! s.empty())
    {
        *size = s.size();
        auto data_ = s.data();
        s = {};
        return data_;
    }
    *size = 0;
    return nullptr;
}


// The public symbols are defined in per-symbol impl fragments below;
// this file owns the shared engine machinery and aggregates them.
#include "Lua/Context.ipp"
#include "Lua/Function.ipp"
#include "Lua/Param.ipp"
#include "Lua/Scope.ipp"
#include "Lua/String.ipp"
#include "Lua/Table.ipp"
#include "Lua/Value.ipp"
#include "Lua/registerHelper.ipp"

} // lua
} // mrdocs
